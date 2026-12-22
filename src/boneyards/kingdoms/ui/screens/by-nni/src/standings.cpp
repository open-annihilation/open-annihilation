// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "standings.hpp"

#include <algorithm>
#include <string>

namespace oa::boneyards::kingdoms_ui_screens_by_nni {
namespace {

/// The headline of the player's own profile.
constexpr std::string_view kOwnProfile = "Your Profile";

/// The headlines about ladders.
constexpr struct {
    std::string_view title{};
    Ladder ladder{};
} kHeadlines[] = {
    {"Duels", {1, 0}},
    {"Winner Take All", {2, 0}},
    {"Aramon", {4, 1}},
    {"Veruna", {4, 2}},
    {"Zhon", {4, 3}},
    {"Taros", {4, 4}},
    {"Creon", {4, 5}},
    {"Darien Crusades", {5, {}}},
};

/// The fields of a standing the pages name.
constexpr const char* kStandingFields[] = {
    "ADJ",  "AGT", "CAS",  "CPG",   "DOD", "FL10", "FWP",   "GAS",      "GC",        "GS",
    "GT",   "KIL", "KPG",  "LCSTR", "LGD", "LGM",  "LGR",   "LPA",      "LPT",       "LPV",
    "LPZ",  "LS",  "LVA",  "LVE",   "LVG", "LVL",  "LVP",   "LVT",      "LVV",       "LVZ",
    "MANA", "STR", "STRC", "T1FWP", "T1L", "T1W",  "T2FWP", "T2L",      "T2W",       "T3FWP",
    "T3L",  "T3W", "TC",   "UB",    "VVA", "VVE",  "VVG",   "VVL",      "VVT",       "VVV",
    "VVZ",  "WPA", "WPT",  "WPV",   "WPZ", "WS",   "WVP",   "USERRANK", "USERSCORE",
};

} // namespace

std::optional<Ladder> headline_ladder(std::string_view title) {
    const auto found =
        std::ranges::find(kHeadlines, title, [](const auto& row) { return row.title; });
    return found != std::end(kHeadlines) ? std::optional(found->ladder) : std::nullopt;
}

void Standings::take_profile(const screens::ProfileFields& reply) {
    kingdoms_ui_screens_by_profile::add_profile_fields(reply, profile_);
}

void Standings::take_ladder(int32_t id, int32_t division, const screens::ProfileFields& reply) {
    auto place = std::ranges::find_if(standings_, [&](const Standing& each) {
        return each.id == id && each.division == division;
    });
    if (place == standings_.end())
        place = standings_.insert(standings_.end(), {id, division});
    PageFields& fields = place->fields;
    fields["ladder_id"] = std::to_string(id);
    fields["ladder_subid"] = std::to_string(division);
    screens::ProfileFields source = reply;
    for (const char* key : kStandingFields)
        if (std::string text;
            kingdoms_ui_screens_by_profile::read_profile_field(&source, key, text))
            fields[key] = text;
}

bool Standings::in_crusades() const {
    const auto side = profile_.find("CRUSADES_ALLEGIANCE");
    return side != profile_.end() && !side->second.empty();
}

PageFields Standings::of(std::string_view title) const {
    if (const auto ladder = headline_ladder(title)) {
        const auto found = std::ranges::find_if(standings_, [&](const Standing& each) {
            return each.id == ladder->id &&
                   each.division == ladder->division.value_or(each.division);
        });
        if (found != standings_.end()) {
            PageFields fields = profile_;
            fields.insert(found->fields.begin(), found->fields.end());
            return fields;
        }
    }
    return title == kOwnProfile ? profile_ : PageFields{};
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni
