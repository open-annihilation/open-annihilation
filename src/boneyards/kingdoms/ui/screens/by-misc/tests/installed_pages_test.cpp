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
#include "oa/platform/fonts.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace by = oa::boneyards::kingdoms_ui_screens_by_profile;
namespace html = oa::boneyards::html;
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
    bool ranks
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
    html::document_init(page.document, by::page_environment(files, &fonts, ranks));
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
        lay_out(page, files, fonts, known.file, kFields, known.ranks);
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
            // A rank is drawn; a map keeps the pattern of a picture not come yet.
            OA_CHECK(image.loaded == known.ranks);
            const auto* surface = html::document_surface_16(page.document);
            OA_CHECK(surface != nullptr);
            if (surface == nullptr || known.ranks)
                continue;
            std::vector<uint16_t> shown;
            // The pattern stands on the row above the picture's bottom edge.
            for (int32_t row = image.head.y - image.height; row < image.head.y; ++row) {
                const uint16_t* first =
                    surface->pixels + row * html::html_even_pixel_pitch(*surface) + image.head.x;
                shown.insert(shown.end(), first, first + image.width);
            }
            OA_CHECK(std::ranges::find(shown, html::k_canvas_clear_16) == shown.end());
            std::ranges::sort(shown);
            const auto repeated = std::ranges::unique(shown);
            OA_CHECK(repeated.begin() - shown.begin() > 8);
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
    namespace misc = oa::boneyards::kingdoms_ui_screens_by_misc;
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
        lay_out(before, files, fonts, std::string(request.file), {}, false);
        for (const TerritoryAnswer& answer : answers) {
            OA_CHECK(oa::boneyards::kingdoms_crusades::apply_answer(&data, answer));
            for (const auto& [key, text] : misc::answer_fields(data, answer))
                fields[key] = text;
        }
        request.complete(files, fields);
        lay_out(after, files, fonts, std::string(request.file), fields, false);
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
    namespace misc = oa::boneyards::kingdoms_ui_screens_by_misc;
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
        html::service_fonts_clear(fonts);
        oa::platform::font_library_close(library);
    }
    check_installed_briefing(files);
    return oa::test::check_exit_status();
}
