// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign mission tables and the units a mission allows.

#include "oa/kingdoms/data/campaign.hpp"

#include "oa/data/mission_table.hpp"
#include "oa/formats/tdf.hpp"

#include <cstdint>

namespace oa::kingdoms::data::campaign {
namespace {

constexpr char kMissionOverflow[] = "the campaign names more missions than the table holds";
constexpr char kUnitOverflow[] = "the mission names more units than the list holds";

void copy_text(char* out, std::size_t size, const char* text) noexcept {
    if (size == 0)
        return;
    std::size_t used = 0;
    if (text != nullptr) {
        while (used + 1 < size && text[used] != '\0') {
            out[used] = text[used];
            ++used;
        }
    }
    out[used] = '\0';
    while (used + 1 < size) {
        ++used;
        out[used] = '\0';
    }
}

void note_failure(char* error, std::size_t size, const oa::formats::tdf::ParseError& failure) {
    const auto message = oa::formats::tdf::describe(failure);
    copy_text(error, size, message.c_str());
}

} // namespace

CampaignLoad load_campaign(std::string_view text, std::string_view language) {
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    oa::formats::tdf::ParseError failure;
    if (!oa::formats::tdf::parse_text(
            &document, text.data(), static_cast<uint32_t>(text.size()), false, &failure
        )) {
        CampaignLoad load;
        note_failure(load.error, sizeof load.error, failure);
        oa::formats::tdf::document_free(&document);
        return load;
    }

    CampaignLoad load;
    load.ok = true;
    const int32_t count =
        oa::data::mission_table::count_missions(document.root, campaign_mission_capacity);
    if (count == campaign_mission_capacity &&
        oa::data::mission_table::mission_block(document.root, campaign_mission_capacity) !=
            nullptr) {
        load.ok = false;
        copy_text(load.error, sizeof load.error, kMissionOverflow);
    }
    for (int32_t index = 0; index < count; ++index) {
        const oa::formats::tdf::Block* block =
            oa::data::mission_table::mission_block(document.root, index);
        char name[campaign_text_capacity]{};
        char file[campaign_text_capacity]{};
        oa::data::mission_table::mission_title(block, language, name, sizeof name);
        oa::data::mission_table::mission_file(block, file, sizeof file);
        CampaignMission& mission = load.table.missions[load.table.count];
        copy_text(mission.name, sizeof mission.name, name);
        copy_text(mission.file, sizeof mission.file, file);
        ++load.table.count;
    }
    oa::formats::tdf::document_free(&document);
    return load;
}

MissionUnitLoad load_mission_units(std::string_view text) {
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    oa::formats::tdf::ParseError failure;
    if (!oa::formats::tdf::parse_text(
            &document, text.data(), static_cast<uint32_t>(text.size()), false, &failure
        )) {
        MissionUnitLoad load;
        note_failure(load.error, sizeof load.error, failure);
        oa::formats::tdf::document_free(&document);
        return load;
    }

    MissionUnitLoad load;
    load.ok = true;
    const uint32_t count = oa::formats::tdf::child_count(document.root);
    for (uint32_t index = 0; index < count; ++index) {
        if (load.units.count == mission_unit_capacity) {
            load.ok = false;
            copy_text(load.error, sizeof load.error, kUnitOverflow);
            break;
        }
        const oa::formats::tdf::Block* block = oa::formats::tdf::child_at(document.root, index);
        const char* source = block != nullptr && block->name != nullptr ? block->name : "";
        copy_text(load.units.units[load.units.count], campaign_text_capacity, source);
        ++load.units.count;
    }
    oa::formats::tdf::document_free(&document);
    return load;
}

} // namespace oa::kingdoms::data::campaign
