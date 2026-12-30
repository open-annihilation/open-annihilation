// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the pages about the Crusades and their territories read. An answer
// first gives the texts made from it, and then its own fields as they came.

#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"

#include "oa/base/text.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_misc {
namespace {

namespace language = oa::kingdoms::ui::language;
using kingdoms_crusades::CrusadesData;
using kingdoms_crusades::Owner;
using kingdoms_crusades::Territory;
using kingdoms_ui_screens_by_meta::TerritoryPage;

constexpr std::string_view kOverviewPage = "boneyards/Profile/TAK_overview.htm";
constexpr std::string_view kHeldPage = "boneyards/Profile/TAK_history.htm";
constexpr std::string_view kContestedPage = "boneyards/Profile/TAK_reconhistory.htm";

/// The field that keeps a map's name until its words are read. No page names it.
constexpr std::string_view kBriefingMap = "map to brief on";

/// Reads a numbered field's bits; 0 when the answer has no such field.
int32_t number_of(const ServiceAnswerField* field) {
    constexpr int decimal = 10;
    if (field == nullptr)
        return 0;
    const unsigned long value = std::strtoul(field->value.c_str(), nullptr, decimal);
    return static_cast<int32_t>(static_cast<uint32_t>(value));
}

/// Returns a field as a page prints it: an unsigned number as a signed one too.
std::string printed(const ServiceAnswerField& field) {
    return field.kind == AnswerFieldKind::unsigned_number ? std::to_string(number_of(&field))
                                                          : field.value;
}

/// Adds a name to a list of them.
void add_name(std::string& names, const std::string& name) {
    if (!names.empty())
        names += ", ";
    names += name;
}

/// Returns how much of the map a side holds, in whole percent.
std::string held_percent(const CrusadesData& data, Owner side) {
    constexpr double whole = 100.0;
    const auto& territories = data.map.territories;
    const auto held = std::ranges::count(territories, side, &Territory::owner);
    const double part = static_cast<double>(held) / static_cast<double>(territories.size());
    return std::to_string(static_cast<int32_t>(part * whole));
}

/// The names under which a page reads what a side needs.
struct NeededKeys {
    Owner side{};
    const char* list{};    ///< the answer's list of territories
    const char* names{};   ///< all of them
    const char* missing{}; ///< those the side does not hold
};

constexpr NeededKeys kNeeded[] = {
    {Owner::honor, "req_honor", "req_hterr_names", "cur_hterr_mnames"},
    {Owner::terror, "req_terror", "req_tterr_names", "cur_tterr_mnames"},
};

void add_overview(const CrusadesData& data, const ServiceAnswer& answer, PageFields& fields) {
    fields["cur_honor_pct"] = held_percent(data, Owner::honor);
    fields["cur_terror_pct"] = held_percent(data, Owner::terror);
    for (const NeededKeys& needed : kNeeded) {
        const ServiceAnswerField* sent = answer.find(needed.list);
        if (sent == nullptr)
            continue;
        std::string names;
        std::string missing;
        int32_t terr_id{};
        const char* list = sent->value.c_str();
        while (kingdoms_crusades::next_listed_id(&list, &terr_id)) {
            const int index = kingdoms_crusades::find_territory(data.map, terr_id);
            if (index < 0)
                continue;
            const Territory& territory = data.map.territories[static_cast<std::size_t>(index)];
            add_name(names, territory.name);
            if (territory.owner != needed.side)
                add_name(missing, territory.name);
        }
        if (!names.empty())
            fields[needed.names] = std::move(names);
        if (!missing.empty())
            fields[needed.missing] = std::move(missing);
    }
}

void add_status(const Territory& territory, const ServiceAnswer& answer, PageFields& fields) {
    if (answer.find("time_cont") != nullptr)
        fields["time_cont_s"] = territory.contest_duration;
}

void add_history(const Territory& /*territory*/, const ServiceAnswer& answer, PageFields& fields) {
    for (const std::string house : {"house1", "house2", "house3"}) {
        const auto side = static_cast<Owner>(number_of(answer.find(house + "_alleg")));
        if (side == Owner::honor)
            fields[house + "_alleg_s"] = ", " + worded("Honor");
        else if (side == Owner::terror)
            fields[house + "_alleg_s"] = ", " + worded("Terror");
    }
}

/// Returns the words for who holds a territory.
const char* holder(Owner owner) {
    switch (owner) {
    case Owner::honor:
        return "Order of Honor";
    case Owner::terror:
        return "Council of Terror";
    case Owner::contested:
        break;
    }
    return "Contested";
}

void add_map(const Territory& territory, const ServiceAnswer& answer, PageFields& fields) {
    if (!territory.map_name.empty())
        fields[std::string(kBriefingMap)] = territory.map_name;
    if (answer.find("map_races_allowed") != nullptr) {
        if (!territory.honor_races.empty())
            fields["hmap_races"] = territory.honor_races;
        if (!territory.terror_races.empty())
            fields["tmap_races"] = territory.terror_races;
    }
    fields["influence"] = worded(holder(territory.owner));
    const auto add_rule = [&](const char* sent, const char* shown, std::optional<bool> on) {
        if (answer.find(sent) != nullptr)
            fields[shown] = worded(on.value_or(false) ? "On" : "Off");
    };
    add_rule("on_death", "on_death_t", territory.on_death);
    add_rule("map_revealed", "map_revealed_t", territory.map_revealed);
    add_rule("los", "los_t", territory.line_of_sight);
    if (const ServiceAnswerField* map = answer.find("map_name"))
        fields["map"] = '"' + map->value + '"';
}

/// @quirk Each of these texts is the name of the house after the one it is called by.
void add_recon(const Territory& territory, const ServiceAnswer& answer, PageFields& fields) {
    constexpr std::pair<const char*, const char*> followers[] = {
        {"hhouse1_name_s", "hhouse2_name"},
        {"hhouse2_name_s", "hhouse3_name"},
        {"thouse1_name_s", "thouse2_name"},
        {"thouse2_name_s", "thouse3_name"},
    };
    for (const auto& [shown, sent] : followers)
        if (const ServiceAnswerField* house = answer.find(sent))
            fields[shown] = ',' + house->value;
    if (answer.find("momentum") == nullptr)
        return;
    fields["hmomentum"] = std::to_string(territory.honor_momentum);
    fields["tmomentum"] = std::to_string(territory.terror_momentum);
    if (!territory.momentum_line.empty())
        fields["momentum_s"] = territory.momentum_line;
}

/// An answer about one territory, and what makes its texts.
struct KnownAnswer {
    std::string_view command{};
    void (*add)(const Territory& territory, const ServiceAnswer& answer, PageFields& fields){};
};

constexpr KnownAnswer kTerritoryAnswers[] = {
    {"terr_status", add_status},
    {"terr_hist", add_history},
    {"metagame_mapinfo", add_map},
    {"terr_recon", add_recon},
};

/// Adds the texts made from an answer.
/// @return false when no page reads the answer
bool add_made_texts(const CrusadesData& data, const ServiceAnswer& answer, PageFields& fields) {
    if (answer.command == "metagame_overview") {
        if (data.map.territories.empty())
            return false;
        add_overview(data, answer, fields);
        return true;
    }
    const auto* known = std::ranges::find(kTerritoryAnswers, answer.command, &KnownAnswer::command);
    if (known == std::end(kTerritoryAnswers))
        return false;
    const int32_t terr_id = number_of(answer.find("terr_id"));
    const int index = kingdoms_crusades::find_territory(data.map, terr_id);
    if (terr_id == 0 || index < 0)
        return false;
    known->add(data.map.territories[static_cast<std::size_t>(index)], answer, fields);
    return true;
}

bool same_kind(const char* kind, std::string_view name) {
    return kind != nullptr && oa::base::text::iequals(kind, name);
}

/// Reads the words that come with a map; empty when there are none.
std::string map_words(const oa::AssetStore& files, const std::string& map) {
    std::string base;
    std::optional<oa::AssetData> description;
    std::optional<oa::AssetData> terrain;
    const std::string error = oa::kingdoms::ui::screens_skirmish::read_map_package_file(
        files, map, {}, base, description, terrain
    );
    if (!error.empty())
        return {};
    if (const char* const packed =
            language::file_text(description ? base + ".txt" : language::map_text_file(map)))
        return packed;
    std::vector<uint8_t> bytes;
    if (description) {
        const auto package = oa::open_hpi_file(description->source);
        if (package.ok() && package.value->lookup(base + ".txt"))
            if (auto text = package.value->read(base + ".txt"); text.ok())
                bytes = std::move(*text.value);
    } else if (auto text = files.read_if_present("maps/" + map + ".txt"))
        bytes = std::move(text->bytes);
    return {bytes.begin(), bytes.end()};
}

} // namespace

void fill_page_picture(
    const oa::AssetStore& files,
    const char* kind,
    const char* param,
    uint16_t* samples,
    int32_t width,
    int32_t height
) {
    if (same_kind(kind, "rank") || same_kind(kind, "metarank")) {
        kingdoms_ui_screens_by_profile::draw_rank(files, kind, param, samples, width, height);
        return;
    }
    if (!same_kind(kind, "minimap") || samples == nullptr)
        return;
    oa::kingdoms::ui::screens_skirmish::Preview preview;
    const std::string name = param == nullptr ? std::string{} : param;
    preview.read(files, name, nullptr);
    preview.place(samples, width, height);
}

PageFields territory_fields(const Territory& territory) {
    return {
        {"territoryname", worded(territory.name)},
        {"descriptbox", worded(territory.description)},
        {"map_type", worded(territory.map_type)}
    };
}

kingdoms_ui_screens_by_profile::PageRequest
territory_page(TerritoryPage page, const Territory& territory) {
    kingdoms_ui_screens_by_profile::PageRequest request;
    request.file = kContestedPage;
    request.heading = "Territory Details";
    if (page == TerritoryPage::overview) {
        request.file = kOverviewPage;
        request.heading = "Overview";
    } else if (page == TerritoryPage::held)
        request.file = kHeldPage;
    request.fields = territory_fields(territory);
    request.complete = add_map_briefing;
    request.pictures = fill_page_picture;
    return request;
}

PageFields answer_fields(const CrusadesData& data, const ServiceAnswer& answer) {
    PageFields fields;
    if (!add_made_texts(data, answer, fields))
        return {};
    for (const ServiceAnswerField& field : answer.fields)
        fields[field.key] = printed(field);
    return fields;
}

void add_map_briefing(const oa::AssetStore& files, PageFields& fields) {
    const auto wanted = fields.find(kBriefingMap);
    if (wanted == fields.end())
        return;
    const std::string map = std::move(wanted->second);
    fields.erase(wanted);
    std::string words = map_words(files, map);
    if (words.empty())
        return;
    // The first letter stays, whatever it is.
    words.resize(std::max(words.find_last_not_of(" \n\r") + 1, std::size_t{1}));
    words.resize(std::min(words.find('\0'), words.size()));
    fields["map_descriptbox"] = std::move(words);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_misc
