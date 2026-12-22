// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fields of the pages about the Crusades and their territories, against
// recorded cases: what a page has as it opens, the texts made from each
// answer, the answer's own fields after them, and the words of a map.

#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "territory_page_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
using oa::boneyards::AnswerFieldKind;
using oa::boneyards::TerritoryAnswer;
using oa::boneyards::kingdoms_crusades::apply_answer;
using oa::boneyards::kingdoms_crusades::CrusadesData;
using oa::boneyards::kingdoms_crusades::Owner;
using oa::boneyards::kingdoms_crusades::Territory;
using oa::boneyards::kingdoms_ui_screens_by_meta::TerritoryPage;
using namespace oa::boneyards::kingdoms_ui_screens_by_misc;

/// Data with a territory for each owner, whose ids go up from 1.
CrusadesData data_with(std::string_view owners) {
    CrusadesData data{};
    for (const char owner : owners) {
        Territory territory{};
        territory.terr_id = static_cast<int32_t>(data.map.territories.size()) + 1;
        territory.owner = static_cast<Owner>(owner - '0');
        data.map.territories.push_back(territory);
    }
    return data;
}

/// Applies an answer as the War Room does, and returns what it gives the page.
PageFields fields_of(CrusadesData& data, const TerritoryAnswer& answer) {
    OA_CHECK(apply_answer(&data, answer));
    return answer_fields(data, answer);
}

/// Whether two lists of fields are the same; says how they differ.
bool same(const PageFields& got, const PageFields& wanted) {
    if (got == wanted)
        return true;
    for (const auto* list : {&got, &wanted}) {
        std::fputs(list == &got ? "got:\n" : "wanted:\n", stderr);
        for (const auto& [key, text] : *list)
            std::fprintf(stderr, "  %s = '%s'\n", key.c_str(), text.c_str());
    }
    return false;
}

/// The texts a recorded case gave the page, in the order given.
template <std::size_t Count>
std::vector<GivenText> given_in(const GivenText (&given)[Count], std::size_t test_case) {
    std::vector<GivenText> texts;
    for (const GivenText& text : given)
        if (static_cast<std::size_t>(text.test_case) == test_case)
            texts.push_back(text);
    return texts;
}

/// Whether a text is the one a case gave the page.
bool is_given(const std::string& text, const GivenText& given) {
    return text.size() == given.length &&
           (given.text == nullptr || text == std::string_view(given.text, given.length));
}

/// Checks that each named field has the case's text at its place, and that
/// the texts and the names are as many.
void check_given(
    const PageFields& fields,
    const std::vector<GivenText>& given,
    std::initializer_list<const char*> names,
    const char* case_name
) {
    std::size_t at = 0;
    for (const char* name : names) {
        const auto field = fields.find(name);
        const bool right =
            field != fields.end() && at < given.size() && is_given(field->second, given[at]);
        if (!right)
            std::fprintf(stderr, "case '%s', field %s\n", case_name, name);
        OA_CHECK(right);
        ++at;
    }
    OA_CHECK(at == given.size());
}

/// What a page has as it opens: the territory's three texts, each from its own place.
void check_opened_page() {
    // Where the recorded territory keeps its name, description and map type.
    constexpr int64_t territory_size = 0x240;
    constexpr int64_t places[] = {0x25, 0x35, 0x1e3};
    const char* const names[] = {"territoryname", "descriptbox", "map_type"};
    int opened = 0;
    for (const OpenPageCase& recorded : open_page_cases) {
        // The case past the list and the one without a page give nothing.
        OA_CHECK(recorded.call_count == 0 || recorded.call_count == std::size(names));
        if (recorded.call_count == 0)
            continue;
        ++opened;
        std::vector<Territory> territories(2);
        for (std::size_t i = 0; i < territories.size(); ++i) {
            territories[i].name = "name " + std::to_string(i);
            territories[i].description = "description " + std::to_string(i);
            territories[i].map_type = "type " + std::to_string(i);
        }
        PageFields wanted;
        for (std::size_t at = 0; at < std::size(names); ++at) {
            const int64_t from = open_page_calls[recorded.first_call + at].arguments[2].offset;
            const Territory& holder =
                territories.at(static_cast<std::size_t>(from / territory_size));
            const std::string* const texts[] = {
                &holder.name, &holder.description, &holder.map_type
            };
            for (std::size_t place = 0; place < std::size(places); ++place)
                if (from % territory_size == places[place])
                    wanted[names[at]] = *texts[place];
        }
        OA_CHECK(wanted.size() == std::size(names));
        OA_CHECK(same(territory_fields(territories.at(recorded.index)), wanted));
    }
    OA_CHECK(opened == 2);
}

/// The page of each kind, its title and what it starts with.
void check_pages() {
    Territory territory{};
    territory.name = "Altus";
    territory.description = "The first briefing.";
    territory.map_type = "Coastal";

    const struct {
        TerritoryPage page{};
        std::string_view file{};
        std::string_view heading{};
    } pages[] = {
        {TerritoryPage::overview, "boneyards/Profile/TAK_overview.htm", "Overview"},
        {TerritoryPage::held, "boneyards/Profile/TAK_history.htm", "Territory Details"},
        {TerritoryPage::contested, "boneyards/Profile/TAK_reconhistory.htm", "Territory Details"},
    };

    for (const auto& known : pages) {
        const auto request = territory_page(known.page, territory);
        OA_CHECK(request.file == known.file && request.heading == known.heading);
        OA_CHECK(same(request.fields, territory_fields(territory)));
        OA_CHECK(request.complete == add_map_briefing);
        OA_CHECK(request.pictures == fill_page_picture);
    }
}

/// The names and ids of the recorded overview's territories.
constexpr std::pair<const char*, int32_t> kOverviewLands[] = {
    {"Altus", 0x1},
    {"Estoril", 0x23},
    {"Kandra", 0x2e3},
    {"Lihr Gate", 0x4a},
    {"Sutek", 0x5},
    {"Veldt", 0x6b},
    {"Taros Reach", 0x7},
};

/// The names of what one side needs, for one recorded set.
template <typename Case, std::size_t Count, std::size_t Texts>
void check_needed(
    const Case (&cases)[Count],
    const char* const (&lists)[Count],
    const std::string_view (&owners)[Count],
    const GivenText (&given)[Texts],
    const char* sent_as,
    const char* names_as,
    const char* missing_as
) {
    for (std::size_t at = 0; at < Count; ++at) {
        CrusadesData data = data_with(owners[at]);
        OA_CHECK(data.map.territories.size() == std::size(kOverviewLands));
        for (std::size_t land = 0; land < std::size(kOverviewLands); ++land) {
            data.map.territories[land].name = kOverviewLands[land].first;
            data.map.territories[land].terr_id = kOverviewLands[land].second;
        }
        TerritoryAnswer answer{"metagame_overview", {}};
        if (lists[at] != nullptr)
            answer.fields.push_back({sent_as, lists[at]});
        const PageFields fields = fields_of(data, answer);
        const auto texts = given_in(given, at);
        if (texts.size() == 4)
            check_given(
                fields,
                texts,
                {"cur_honor_pct", "cur_terror_pct", names_as, missing_as},
                cases[at].name
            );
        else if (texts.size() == 3)
            check_given(
                fields, texts, {"cur_honor_pct", "cur_terror_pct", names_as}, cases[at].name
            );
        else
            check_given(fields, texts, {"cur_honor_pct", "cur_terror_pct"}, cases[at].name);
        // Nothing else but the list itself, as it was sent.
        OA_CHECK(fields.size() == texts.size() + (lists[at] != nullptr ? 1 : 0));
        if (lists[at] != nullptr)
            OA_CHECK(fields.at(sent_as) == lists[at]);
    }
}

/// How much of the map each side holds, for one recorded set.
template <std::size_t Count, std::size_t Texts>
void check_shares(const std::string_view (&owners)[Count], const GivenText (&given)[Texts]) {
    for (std::size_t at = 0; at < Count; ++at) {
        CrusadesData data = data_with(owners[at]);
        const std::string name(owners[at]);
        check_given(
            fields_of(data, {"metagame_overview", {}}),
            given_in(given, at),
            {"cur_honor_pct", "cur_terror_pct"},
            name.c_str()
        );
    }
}

void check_overview() {
    check_needed(
        overview_honor_cases,
        overview_honor_lists,
        overview_honor_owners,
        overview_honor_given,
        "req_honor",
        "req_hterr_names",
        "cur_hterr_mnames"
    );
    check_needed(
        overview_terror_cases,
        overview_terror_lists,
        overview_terror_owners,
        overview_terror_given,
        "req_terror",
        "req_tterr_names",
        "cur_tterr_mnames"
    );
    check_shares(overview_share_owners, overview_share_given);
    check_shares(overview_hundred_owners, overview_hundred_given);

    // A map that is not loaded has nothing to show.
    CrusadesData none{};
    OA_CHECK(answer_fields(none, {"metagame_overview", {{"req_honor", "1"}}}).empty());
}

/// Each field as it was sent, a count as a signed number.
void check_sent_fields() {
    constexpr int32_t whole = 1, count = 2, words = 3;
    for (std::size_t at = 0; at < std::size(sent_fields_cases); ++at) {
        const SentField& sent = sent_fields_inputs[at];
        const auto texts = given_in(sent_fields_given, at);
        // A field of no known type never arrives, and a closed page takes nothing.
        if (texts.empty())
            continue;
        TerritoryAnswer answer{"terr_status", {{"terr_id", "1"}}};
        if (sent.kind == whole)
            answer.fields.push_back(
                {"the_field", std::to_string(static_cast<int32_t>(sent.number))}
            );
        else if (sent.kind == count)
            answer.fields.push_back(
                {"the_field", std::to_string(sent.number), AnswerFieldKind::unsigned_number}
            );
        else {
            OA_CHECK(sent.kind == words);
            answer.fields.push_back({"the_field", std::string(sent.text)});
        }
        CrusadesData data = data_with("0");
        check_given(fields_of(data, answer), texts, {"the_field"}, sent_fields_cases[at].name);
    }
}

void check_history() {
    for (std::size_t at = 0; at < std::size(history_page_cases); ++at) {
        const auto side =
            std::to_string(static_cast<int32_t>(history_page_cases[at].territories_t0_id));
        CrusadesData data = data_with("0");
        const PageFields fields = fields_of(
            data,
            {"terr_hist",
             {{"terr_id", "1"},
              {"house1_alleg", side},
              {"house2_alleg", side},
              {"house3_alleg", side}}}
        );
        const auto texts = given_in(history_page_given, at);
        if (texts.empty())
            OA_CHECK(fields.size() == 4);
        else
            check_given(
                fields,
                texts,
                {"house1_alleg_s", "house2_alleg_s", "house3_alleg_s"},
                history_page_cases[at].name
            );
    }
}

void check_map() {
    for (std::size_t at = 0; at < std::size(map_page_cases); ++at) {
        const MapPageCase& recorded = map_page_cases[at];
        const auto texts = given_in(map_page_given, at);
        CrusadesData data = data_with("0");
        data.map.territories[0].owner = static_cast<Owner>(recorded.territories_t0_owner);
        const std::string number = std::to_string(recorded.territories_t0_id);
        TerritoryAnswer answer{"metagame_mapinfo", {{"terr_id", "1"}}};
        if (texts.size() == 4) {
            for (const char* rule : {"on_death", "map_revealed", "los"})
                answer.fields.push_back({rule, number});
            check_given(
                fields_of(data, answer),
                texts,
                {"influence", "on_death_t", "map_revealed_t", "los_t"},
                recorded.name
            );
        } else if (texts.size() == 2) {
            answer.fields.push_back({"map_name", std::string(map_page_texts[at])});
            check_given(fields_of(data, answer), texts, {"influence", "map"}, recorded.name);
        } else
            check_given(fields_of(data, answer), texts, {"influence"}, recorded.name);
    }

    // A rule that is off, and the races each side may play.
    CrusadesData data = data_with("0");
    const PageFields fields = fields_of(
        data,
        {"metagame_mapinfo",
         {{"terr_id", "1"},
          {"on_death", "0"},
          {"map_revealed", "0"},
          {"los", "0"},
          {"map_races_allowed", "HATZ"}}}
    );
    for (const char* rule : {"on_death_t", "map_revealed_t", "los_t"})
        OA_CHECK(fields.at(rule) == "Off");
    OA_CHECK(!data.map.territories[0].honor_races.empty());
    OA_CHECK(fields.at("hmap_races") == data.map.territories[0].honor_races);
    OA_CHECK(fields.at("tmap_races") == data.map.territories[0].terror_races);
    // They are made from this answer alone: the next one has no races.
    const PageFields next = fields_of(data, {"metagame_mapinfo", {{"terr_id", "1"}}});
    OA_CHECK(!next.contains("hmap_races") && !next.contains("tmap_races"));
}

void check_recon() {
    for (std::size_t at = 0; at < std::size(recon_page_cases); ++at) {
        const std::string house(recon_page_texts[at]);
        CrusadesData data = data_with("0");
        check_given(
            fields_of(
                data,
                {"terr_recon",
                 {{"terr_id", "1"},
                  {"hhouse2_name", house},
                  {"hhouse3_name", house},
                  {"thouse2_name", house},
                  {"thouse3_name", house}}}
            ),
            given_in(recon_page_given, at),
            {"hhouse1_name_s", "hhouse2_name_s", "thouse1_name_s", "thouse2_name_s"},
            recon_page_cases[at].name
        );
    }
    // Each text is the name after its own, and the momentum is the territory's.
    CrusadesData data = data_with("0");
    const PageFields fields = fields_of(
        data,
        {"terr_recon",
         {{"terr_id", "1"},
          {"hhouse2_name", "two"},
          {"hhouse3_name", "three"},
          {"thouse2_name", "deux"},
          {"thouse3_name", "trois"},
          {"momentum", "HHT"}}}
    );
    OA_CHECK(fields.at("hhouse1_name_s") == ",two" && fields.at("hhouse2_name_s") == ",three");
    OA_CHECK(fields.at("thouse1_name_s") == ",deux" && fields.at("thouse2_name_s") == ",trois");
    OA_CHECK(fields.at("hmomentum") == "2" && fields.at("tmomentum") == "1");
    OA_CHECK(!data.map.territories[0].momentum_line.empty());
    OA_CHECK(fields.at("momentum_s") == data.map.territories[0].momentum_line);
    // A side level with the other is not named.
    OA_CHECK(!fields_of(
                  data, {"terr_recon", {{"terr_id", "1"}, {"momentum", "HT"}}}
    ).contains("momentum_s"));
}

/// The contest's length is written only by an answer that has it, and a field
/// the service sends itself replaces a made text of the same name.
void check_status_and_order() {
    CrusadesData data = data_with("0");
    const PageFields timed =
        fields_of(data, {"terr_status", {{"terr_id", "1"}, {"time_cont", "1501"}}});
    OA_CHECK(!data.map.territories[0].contest_duration.empty());
    OA_CHECK(timed.at("time_cont_s") == data.map.territories[0].contest_duration);
    OA_CHECK(!fields_of(data, {"terr_status", {{"terr_id", "1"}}}).contains("time_cont_s"));
    OA_CHECK(
        fields_of(
            data, {"metagame_mapinfo", {{"terr_id", "1"}, {"influence", "9"}}}
        ).at("influence") == "9"
    );

    // A territory the map does not hold, none at all, and other answers.
    for (const char* id : {"2", "0"})
        OA_CHECK(answer_fields(data, {"terr_status", {{"terr_id", id}}}).empty());
    OA_CHECK(answer_fields(data, {"terr_hist", {{"house1_name", "Lern"}}}).empty());
    OA_CHECK(answer_fields(data, {"terr_allegiance", {{"allegiances", "H"}}}).empty());
}

void write_file(const fs::path& path, std::string_view bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::vector<uint8_t> bytes_of(std::string_view text) {
    return {text.begin(), text.end()};
}

/// The words of a map: from its package before a loose file, and cut at their end.
void check_briefing(const fs::path& scratch) {
    // An answer that names the map, and the page's fields once it is drawn.
    const auto briefed = [](const oa::AssetStore& files, const std::string& map) {
        CrusadesData data = data_with("0");
        PageFields fields =
            fields_of(data, {"metagame_mapinfo", {{"terr_id", "1"}, {"map_name", map}}});
        const std::size_t waiting = fields.size();
        add_map_briefing(files, fields);
        // What waited for the files is gone from the page.
        OA_CHECK(fields.size() == waiting - (fields.contains("map_descriptbox") ? 0 : 1));
        return fields;
    };
    for (std::size_t at = 0; at < std::size(map_briefing_cases); ++at) {
        const BriefingInput& input = map_briefing_inputs[at];
        const fs::path root = scratch / std::to_string(at);
        const fs::path loose = root / "maps" / "Sutek.txt";
        if (input.package == 0)
            write_file(loose, input.text);
        else {
            // The loose words are not the package's.
            write_file(loose, "Loose words.");
            std::vector<oa::HpiWriteFile> packed{
                {"kmap/The Gate.txt", bytes_of(input.text)},
            };
            if (input.package == 1) {
                packed.push_back({"kmap/The Gate.ota", {1}});
                packed.push_back({"kmap/The Gate.tnt", {1}});
            }
            const auto archive = oa::write_hpi(packed);
            write_file(root / "maps" / "Sutek.kmp", std::string(archive.begin(), archive.end()));
        }
        const oa::AssetStore files(root);
        const PageFields fields = briefed(files, "Sutek");
        const auto words = fields.find("map_descriptbox");
        const int32_t kept = map_briefing_kept[at];
        const bool right =
            kept < 0 ? words == fields.end()
                     : words != fields.end() &&
                           words->second == input.text.substr(0, static_cast<std::size_t>(kept));
        if (!right)
            std::fprintf(stderr, "case '%s'\n", map_briefing_cases[at].name);
        OA_CHECK(right);
        // A map that is not installed, and an answer that names none.
        OA_CHECK(!briefed(files, "Elsewhere").contains("map_descriptbox"));
        CrusadesData data = data_with("0");
        PageFields unnamed = fields_of(data, {"metagame_mapinfo", {{"terr_id", "1"}}});
        const PageFields before = unnamed;
        add_map_briefing(files, unnamed);
        OA_CHECK(same(unnamed, before));
    }
}

} // namespace

int main() {
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-territory-pages");
    check_opened_page();
    check_pages();
    check_overview();
    check_sent_fields();
    check_history();
    check_map();
    check_recon();
    check_status_and_order();
    check_briefing(scratch);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
