// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed War Room pages laid out with the fonts, pictures and rules the
// War Room uses: every picture at its file's size, every game picture with the
// kind, numbers and size its page names, and each field among the words.

#include "oa/boneyards/html.hpp"
#include "oa/boneyards/html_host_fonts.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/widgets.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/platform/fonts.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace by = oa::boneyards::kingdoms_ui_screens_by_profile;
namespace html = oa::boneyards::html;
namespace misc = oa::boneyards::kingdoms_ui_screens_by_misc;
namespace skirmish = oa::kingdoms::ui::screens_skirmish;
using oa::boneyards::TerritoryAnswer;
using oa::boneyards::kingdoms_ui_screens_by_misc::PageFields;

/// A picture a page's file names.
struct NamedPicture {
    const char* file{};
    int count{};
};

/// A game picture a page's file names.
struct GamePicture {
    const char* kind{};
    const char* param{};
    int32_t width{};
    int32_t height{};
};

/// What an installed page's file says, read from the files themselves.
struct InstalledPage {
    const char* file{};
    bool ranks{};
    std::vector<NamedPicture> pictures{};
    std::vector<GamePicture> game_pictures{};
};

const std::vector<NamedPicture> kRaces = {
    {"Boneyards\\Metagame\\Aramon.png", 1},
    {"Boneyards\\Metagame\\Veruna.png", 1},
    {"Boneyards\\Metagame\\Zhon.png", 1},
    {"Boneyards\\Metagame\\Taros.png", 1},
};
const std::vector<GamePicture> kPlayerRanks = {
    {"rank", "3", 11, 11}, {"rank", "-1", 11, 11}, {"rank", "-1", 11, 11}, {"rank", "-1", 11, 11}
};

/// The fields the pages are filled with, by the names their files use.
const PageFields kFields = {
    {"PLAYER1_RANK", "3"},
    {"CRUSADES_ALLEGIANCE", "2"},
    {"CRUSADES_RANK", "5"},
    {"map", "Sutek"},
};

/// A page laid out as a War Room dialogue lays it out.
struct LaidOut {
    html::Document document{};
    by::GamePictureSource source{};
    bool painted{};
};

bool field_text(void* context, const char* key, const char** text) {
    const auto& fields = *static_cast<const PageFields*>(context);
    const auto field = fields.find(key);
    if (field == fields.end())
        return false;
    *text = field->second.c_str();
    return true;
}

void lay_out(
    LaidOut& page,
    const oa::AssetStore& files,
    html::ServiceFonts& fonts,
    const std::string& file,
    PageFields fields,
    by::GamePictureDraw pictures
) {
    const auto installed = files.read_if_present(file, oa::LoosePolicy::prefer_loose);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    const std::string markup(installed->bytes.begin(), installed->bytes.end());
    std::size_t size = 0;
    OA_CHECK(
        oa::boneyards::screens::expand_template_tags(
            nullptr, &size, markup.c_str(), field_text, &fields
        )
    );
    std::string text(size, '\0');
    OA_CHECK(
        oa::boneyards::screens::expand_template_tags(
            text.data(), &size, markup.c_str(), field_text, &fields
        )
    );
    text.pop_back();
    page.source = {&files, pictures};
    html::document_init(page.document, by::page_environment(page.source, &fonts));
    html::document_set_width(page.document, by::PageView{}.columns);
    page.painted = html::document_load(page.document, text) && html::document_paint(page.document);
    OA_CHECK(page.painted);
}

/// The width and height a PNG file's header holds.
std::pair<int32_t, int32_t> png_size(const oa::AssetStore& files, std::string name) {
    std::ranges::replace(name, '\\', '/');
    const auto picture = files.read_if_present(name, oa::LoosePolicy::prefer_loose);
    constexpr std::size_t width_at = 16, height_at = 20, header = 24;
    OA_CHECK(picture.has_value() && picture->bytes.size() > header);
    if (!picture || picture->bytes.size() <= header)
        return {};
    const auto number = [&](std::size_t at) {
        const auto& bytes = picture->bytes;
        return (bytes[at] << 24) | (bytes[at + 1] << 16) | (bytes[at + 2] << 8) | bytes[at + 3];
    };
    return {number(width_at), number(height_at)};
}

/// The words of a page in the order they stand in it, a space after each.
std::string words_of(const html::Document& document) {
    std::string words;
    for (const html::TextRun& run : document.texts) {
        words += run.text;
        words += ' ';
    }
    return words;
}

/// The picture's samples on the page, top row first. Its head names the bottom row.
std::vector<uint16_t> picture_samples(const html::Document& document, const html::Image& image) {
    const auto* surface = html::document_surface_16(document);
    const int32_t count = image.width * image.height;
    OA_CHECK(surface != nullptr && surface->pixels != nullptr && count > 0);
    if (surface == nullptr || surface->pixels == nullptr || count <= 0)
        return {};
    const int32_t pitch = html::html_even_pixel_pitch(*surface);
    const int32_t top = image.head.y - image.height + 1;
    const bool inside = top >= 0 && image.head.y < surface->height && image.head.x >= 0 &&
                        image.head.x + image.width <= pitch;
    OA_CHECK(inside);
    if (!inside)
        return {};
    std::vector<uint16_t> shown;
    shown.reserve(static_cast<std::size_t>(count));
    for (int32_t row = top; row <= image.head.y; ++row) {
        const uint16_t* first =
            surface->pixels + static_cast<std::ptrdiff_t>(row) * pitch + image.head.x;
        shown.insert(shown.end(), first, first + image.width);
    }
    return shown;
}

/// A rank matches the profile's badge. A map the installation does not hold stays clear.
void check_drawn(
    const oa::AssetStore& files, const html::Document& document, const html::Image& image
) {
    OA_CHECK(image.loaded);
    const std::vector<uint16_t> shown = picture_samples(document, image);
    const auto samples =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    OA_CHECK(shown.size() == samples);
    if (shown.size() != samples)
        return;
    if (image.game.kind == "minimap") {
        OA_CHECK(std::ranges::count(shown, html::k_canvas_clear_16) == std::ssize(shown));
        return;
    }
    std::vector<uint16_t> badge(samples);
    by::draw_rank(
        files,
        image.game.kind.c_str(),
        image.game.param.c_str(),
        badge.data(),
        image.width,
        image.height
    );
    OA_CHECK(shown == badge);
}

void check_pictures(const oa::AssetStore& files, html::ServiceFonts& fonts) {
    std::vector<NamedPicture> history = kRaces;
    history[1].count = history[2].count = 2;
    const InstalledPage pages[] = {
        {"Boneyards/Templates/gameform.htm", true, {}, kPlayerRanks},
        {"Boneyards/Templates/MGgameform.htm", true, {}, kPlayerRanks},
        {"Boneyards/Templates/gathering.htm", true, {}, {}},
        {"Boneyards/Profile/personal.htm", true, {}, {}},
        {"Boneyards/Profile/Personal_NoName.htm", true, kRaces, {{"metarank", "2 5", 11, 11}}},
        {"Boneyards/Profile/TAK_overview.htm", false, {}, {}},
        {"Boneyards/Profile/TAK_history.htm", false, history, {{"minimap", "Sutek", 128, 128}}},
        {"Boneyards/Profile/TAK_reconhistory.htm",
         false,
         history,
         {{"minimap", "Sutek", 128, 128}}},
    };
    for (const InstalledPage& known : pages) {
        std::printf("page %s\n", known.file);
        LaidOut page;
        lay_out(
            page, files, fonts, known.file, kFields, known.ranks ? nullptr : misc::fill_page_picture
        );
        std::vector<GamePicture> game_pictures;
        int named = 0;
        for (const html::Image& image : page.document.images) {
            if (!image.game_picture) {
                ++named;
                OA_CHECK(image.loaded);
                const auto [width, height] = png_size(files, image.name);
                OA_CHECK(width > 0 && image.width == width && image.source_width == width);
                OA_CHECK(height > 0 && image.height == height && image.source_height == height);
                continue;
            }
            game_pictures.push_back(
                {image.game.kind.c_str(), image.game.param.c_str(), image.width, image.height}
            );
            check_drawn(files, page.document, image);
        }
        int wanted = 0;
        for (const NamedPicture& picture : known.pictures) {
            wanted += picture.count;
            OA_CHECK(std::ranges::count_if(page.document.images, [&](const html::Image& image) {
                         return std::string_view(image.name) == picture.file;
                     }) == picture.count);
        }
        OA_CHECK(named == wanted);
        OA_CHECK(
            std::ranges::equal(
                game_pictures,
                known.game_pictures,
                [](const GamePicture& got, const GamePicture& listed) {
                    return std::string_view(got.kind) == listed.kind &&
                           std::string_view(got.param) == listed.param &&
                           got.width == listed.width && got.height == listed.height;
                }
            )
        );
    }
}

/// Every answer's fields reach the words of the pages about a territory.
void check_words(const oa::AssetStore& files, html::ServiceFonts& fonts) {
    using oa::boneyards::kingdoms_ui_screens_by_meta::TerritoryPage;
    oa::boneyards::kingdoms_crusades::CrusadesData data{};
    auto& territory = data.map.territories.emplace_back();
    territory.terr_id = 1;
    territory.name = "Altus";
    territory.description = "Eastward.";
    const TerritoryAnswer answers[] = {
        {"terr_hist",
         {{"terr_id", "1"}, {"house1_name", "Lern"}, {"house1_alleg", "2"}, {"conq_cnt", "41"}}},
        {"terr_status", {{"terr_id", "1"}, {"time_cont", "1501"}}},
        {"metagame_mapinfo",
         {{"terr_id", "1"}, {"map_name", "Zhon side"}, {"los", "1"}, {"max_units", "173"}}},
        {"terr_recon",
         {{"terr_id", "1"}, {"hhouse1_name", "Elsin"}, {"momentum", "HHT"}, {"fatigue", "86"}}},
        {"metagame_overview", {{"req_honor", "1"}}},
    };

    const struct {
        TerritoryPage page{};
        std::vector<const char*> words{};
    } pages[] = {
        {TerritoryPage::held, {"Altus", "Eastward.", "Lern , Terror", "41", "Zhon side", "173"}},
        {TerritoryPage::contested,
         {"Altus",
          "Eastward.",
          "Lern",
          "41",
          "Zhon side",
          "173",
          "hours",
          "Elsin",
          "86",
          "momentum ( 2 / 3 )"}},
        {TerritoryPage::overview, {"Altus"}},
    };

    for (const auto& known : pages) {
        auto request = misc::territory_page(known.page, territory);
        std::printf("words of %s\n", std::string(request.file).c_str());
        PageFields fields = request.fields;
        LaidOut before, after;
        lay_out(before, files, fonts, std::string(request.file), {}, misc::fill_page_picture);
        for (const TerritoryAnswer& answer : answers) {
            OA_CHECK(oa::boneyards::kingdoms_crusades::apply_answer(&data, answer));
            for (const auto& [key, text] : misc::answer_fields(data, answer))
                fields[key] = text;
        }
        request.complete(files, fields);
        lay_out(after, files, fonts, std::string(request.file), fields, misc::fill_page_picture);
        const std::string plain = words_of(before.document);
        const std::string filled = words_of(after.document);
        for (const char* word : known.words) {
            const bool shown = filled.find(word) != std::string::npos;
            const bool own = plain.find(word) != std::string::npos;
            if (!shown || own)
                std::fprintf(stderr, "word '%s' in: %s\n", word, filled.c_str());
            OA_CHECK(shown && !own);
        }
        // A map's whole name, spaces too, names the picture of the map.
        for (const html::Image& image : after.document.images)
            if (image.game_picture)
                OA_CHECK(std::string_view(image.game.param.c_str()) == "Zhon side");
    }
}

/// The words beside an installed map reach the page, from its package and loose.
void check_installed_briefing(const oa::AssetStore& files) {
    oa::boneyards::kingdoms_crusades::CrusadesData data{};
    data.map.territories.emplace_back().terr_id = 1;
    // The package's file name starts with a space.
    const TerritoryAnswer answer{
        "metagame_mapinfo", {{"terr_id", "1"}, {"map_name", " Barb Coast"}}
    };
    OA_CHECK(oa::boneyards::kingdoms_crusades::apply_answer(&data, answer));
    PageFields fields = misc::answer_fields(data, answer);
    misc::add_map_briefing(files, fields);
    OA_CHECK(fields.contains("map_descriptbox"));
    if (fields.contains("map_descriptbox"))
        std::printf("briefing: %s\n", fields.at("map_descriptbox").c_str());
}

/// A little-endian word of a terrain file.
uint32_t le32(const std::vector<uint8_t>& bytes, std::size_t at) {
    return static_cast<uint32_t>(bytes[at]) | (static_cast<uint32_t>(bytes[at + 1]) << 8) |
           (static_cast<uint32_t>(bytes[at + 2]) << 16) |
           (static_cast<uint32_t>(bytes[at + 3]) << 24);
}

/// A map's terrain and the colours at the end of its kingdom's picture.
struct FiledMap {
    std::vector<uint8_t> ground{};
    std::vector<uint8_t> colours{};
};

bool take_map(const oa::AssetStore& files, const char* name, bool packaged, FiledMap& out) {
    std::optional<oa::AssetData> description;
    std::optional<oa::AssetData> terrain;
    if (packaged) {
        const std::string error =
            skirmish::read_map_package(files, std::string("kmap/") + name, description, terrain);
        if (!error.empty())
            return false;
    } else {
        description = files.read_if_present(std::string("maps/") + name + ".ota");
        terrain = files.read_if_present(std::string("maps/") + name + ".tnt");
    }
    if (!description || !terrain)
        return false;
    std::string text(description->bytes.begin(), description->bytes.end());
    for (char& letter : text)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    const auto named = text.find("kingdom=");
    OA_CHECK(named != std::string::npos);
    if (named == std::string::npos)
        return false;
    const auto stop = text.find(';', named);
    const std::string kingdom = text.substr(named + 8, stop - named - 8);
    const auto palette = files.read_if_present("palettes/" + kingdom + ".pcx");
    constexpr std::size_t ramp = 256 * 3;
    OA_CHECK(palette && palette->bytes.size() > ramp);
    if (!palette || palette->bytes.size() <= ramp)
        return false;
    out.ground = std::move(terrain->bytes);
    out.colours.assign(
        palette->bytes.end() - static_cast<std::ptrdiff_t>(ramp), palette->bytes.end()
    );
    return true;
}

/// The page's element from the terrain file: stored indices through the kingdom's colours,
/// one sample for one from the top left. Index 9 and the uncovered edge stay clear.
struct ExpectedMinimap {
    std::vector<uint16_t> samples{};
    uint32_t across{};
    uint32_t down{};
    int open{};
};

ExpectedMinimap minimap_from_file(const FiledMap& filed, int32_t width, int32_t height) {
    ExpectedMinimap expected;
    const auto cells = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    expected.samples.assign(cells, html::k_canvas_clear_16);
    constexpr std::size_t picture_at = 44;
    if (filed.ground.size() < picture_at + 4)
        return expected;
    const auto picture = static_cast<std::size_t>(le32(filed.ground, picture_at));
    if (filed.ground.size() < picture + 8)
        return expected;
    expected.across = le32(filed.ground, picture);
    expected.down = le32(filed.ground, picture + 4);
    const std::size_t count = static_cast<std::size_t>(expected.across) * expected.down;
    if (count == 0 || filed.ground.size() < picture + 8 + count)
        return expected;
    const uint8_t* indices = filed.ground.data() + picture + 8;
    for (std::size_t i = 0; i < count; ++i) {
        const auto x = static_cast<uint32_t>(i % expected.across);
        const auto y = static_cast<uint32_t>(i / expected.across);
        if (x >= static_cast<uint32_t>(width) || y >= static_cast<uint32_t>(height))
            continue;
        const uint8_t index = indices[i];
        if (index == 9) {
            ++expected.open;
            continue;
        }
        const std::size_t rgb = static_cast<std::size_t>(index) * 3;
        const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + x;
        expected.samples[at] = oa::kingdoms::present::palette::pack_opaque(
            filed.colours[rgb], filed.colours[rgb + 1], filed.colours[rgb + 2]
        );
    }
    return expected;
}

/// An installed map's picture on the history page matches the file, not the room's scaling.
void check_map_picture(
    const oa::AssetStore& files,
    html::ServiceFonts& fonts,
    const char* name,
    bool packaged,
    bool has_open_index
) {
    std::printf("map picture %s\n", name);
    FiledMap filed;
    OA_CHECK(take_map(files, name, packaged, filed));
    if (filed.ground.empty())
        return;
    PageFields fields = kFields;
    fields["map"] = std::string("\"") + name + "\"";
    LaidOut page;
    lay_out(
        page,
        files,
        fonts,
        "Boneyards/Profile/TAK_history.htm",
        std::move(fields),
        misc::fill_page_picture
    );
    const html::Image* picture = nullptr;
    for (const html::Image& image : page.document.images)
        if (image.game_picture && image.game.kind == "minimap")
            picture = &image;
    OA_CHECK(picture != nullptr);
    if (picture == nullptr)
        return;
    OA_CHECK(picture->width == 128 && picture->height == 128);
    OA_CHECK(std::string_view(picture->game.param) == name);
    const ExpectedMinimap expected = minimap_from_file(filed, picture->width, picture->height);
    std::printf(
        "  stored %u by %u, index 9 in %d\n", expected.across, expected.down, expected.open
    );
    OA_CHECK(
        expected.across > 0 && expected.across < 128 && expected.down > 0 && expected.down < 128
    );
    OA_CHECK((expected.open > 0) == has_open_index);
    const std::vector<uint16_t> shown = picture_samples(page.document, *picture);
    OA_CHECK(shown == expected.samples);
    OA_CHECK(!shown.empty() && shown.back() == html::k_canvas_clear_16);
    std::vector<uint16_t> distinct = shown;
    std::ranges::sort(distinct);
    const auto unique = std::ranges::unique(distinct);
    OA_CHECK(unique.begin() - distinct.begin() > 8);
}

/// A page asked for a map before one is named stays the page's clear colour.
void check_unnamed_map(const oa::AssetStore& files, html::ServiceFonts& fonts) {
    PageFields fields = kFields;
    fields.erase("map");
    LaidOut page;
    lay_out(
        page,
        files,
        fonts,
        "Boneyards/Profile/TAK_history.htm",
        std::move(fields),
        misc::fill_page_picture
    );
    bool found = false;
    for (const html::Image& image : page.document.images) {
        if (!image.game_picture)
            continue;
        found = true;
        OA_CHECK(image.game.param.empty());
        const std::vector<uint16_t> shown = picture_samples(page.document, image);
        OA_CHECK(shown.size() == 128u * 128u);
        OA_CHECK(std::ranges::count(shown, html::k_canvas_clear_16) == std::ssize(shown));
    }
    OA_CHECK(found);
}

/// The territory supplier draws the same rank the profile page draws, and it is a real badge.
void check_rank_supplier(const oa::AssetStore& files, html::ServiceFonts& fonts) {
    LaidOut page;
    lay_out(
        page, files, fonts, "Boneyards/Templates/gameform.htm", kFields, misc::fill_page_picture
    );
    bool found = false;
    for (const html::Image& image : page.document.images) {
        if (!image.game_picture || image.game.kind != "rank" || image.game.param != "3")
            continue;
        found = true;
        OA_CHECK(image.width == 11 && image.height == 11);
        const std::vector<uint16_t> shown = picture_samples(page.document, image);
        std::vector<uint16_t> badge(shown.size());
        by::draw_rank(files, "rank", "3", badge.data(), image.width, image.height);
        OA_CHECK(shown == badge);
        OA_CHECK(std::ranges::any_of(shown, [](uint16_t sample) {
            return sample != html::k_canvas_clear_16;
        }));
    }
    OA_CHECK(found);
}

} // namespace

int main() {
    const auto game = oa::test::require_kingdoms_game_directory("the War Room's pages");
    oa::AssetStore files(game);
    files.discover(oa::kingdoms_discovery_plan());
    char error[0x200] = {};
    oa::platform::FontLibrary* library =
        oa::platform::font_library_open(OA_FONTS_DIR, error, sizeof error);
    OA_CHECK(library != nullptr);
    if (library != nullptr) {
        html::ServiceFonts fonts{};
        fonts.service = html::host_font_service(library);
        check_pictures(files, fonts);
        check_words(files, fonts);
        check_map_picture(files, fonts, "Varro Passage", false, false);
        check_map_picture(files, fonts, "Two Sins", true, false);
        check_map_picture(files, fonts, "Waterworks", true, true);
        check_unnamed_map(files, fonts);
        check_rank_supplier(files, fonts);
        html::service_fonts_clear(fonts);
        oa::platform::font_library_close(library);
    }
    check_installed_briefing(files);
    return oa::test::check_exit_status();
}
