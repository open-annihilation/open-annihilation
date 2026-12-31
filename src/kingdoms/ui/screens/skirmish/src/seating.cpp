// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/data/tdf/asset_open.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/ui/team_rules.hpp"

#include <array>
#include <cstdio>
#include <vector>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {

namespace ai = sim::ai::knowledge;
namespace lang = data::languages;
namespace tdf = formats::tdf;
namespace reader = data::tdf::reader;
using reader::DefinitionDocument;

} // namespace

/// Stores the numbered names in their shuffled order.
struct ComputerNames::Lists : reader::AssetSource {
    ai::AiNameList list{};
    std::vector<KingdomsStringObject> slots{};
    std::vector<ai::AiNameText> strings{};
    lang::TranslationTable language{};
    tdf::Document document{};
    const tdf::Block* section{};
    /// Words the names are written with, read only while the names load.
    const lang::TranslationTable* words{};

    ~Lists() {
        lang::translation_table_free(&language);
        tdf::document_free(&document);
    }

    static Lists& get(void* p) { return *static_cast<Lists*>(p); }

    const char* label(const char* key) const { return lang::translate(&language, key); }

    void load(const AssetStore& assets, uint32_t& seed) {
        lang::translation_table_init(&language);
        (void)lang::load_translation_table(
            &language, assets, oa::kingdoms::ui::language::active_word()
        );
        load(assets, seed, language);
    }

    void load(const AssetStore& assets, uint32_t& seed, const lang::TranslationTable& table) {
        constexpr const char* names_file = "GameData/AINames.tdf";
        // Each numbered key needs at least a name, an equals sign and a semicolon.
        constexpr size_t shortest_key = sizeof("Name0=;") - 1;
        const size_t file_bytes = assets.file_size(names_file);
        if (file_bytes == 0 || file_bytes > tdf::max_input_bytes)
            return;
        const auto count = file_bytes / shortest_key;
        slots.resize(count);
        strings.resize(count);
        list.limit = static_cast<oa_ref32>(count * sizeof(KingdomsStringObject));

        store = &assets;
        words = &table;
        ai::AiNameHooks hooks{};
        hooks.context = this;
        hooks.variant = reader::base_variant;
        hooks.build_path = reader::write_base_path;
        hooks.file = reader::asset_open_hooks(*this);
        // A list that does not parse leaves no names: the file is optional.
        hooks.file.describe =
            [](void* p, DefinitionDocument&, void* bytes, int32_t size, int32_t flag, const char*) {
                auto& n = static_cast<Lists&>(*static_cast<reader::AssetSource*>(p));
                (void)tdf::parse_text(
                    &n.document,
                    static_cast<const char*>(bytes),
                    static_cast<uint32_t>(size),
                    flag != 0,
                    nullptr
                );
            };
        hooks.section = [](void* p, DefinitionDocument&, const char* name) {
            auto& n = get(p);
            n.section = tdf::find_child(n.document.root, name);
            return n.section ? 1 : 0;
        };
        hooks.read_text = [](void* p,
                             DefinitionDocument&,
                             char* out,
                             const char* key,
                             uint32_t capacity,
                             const char* fallback) {
            const auto* value = tdf::find_value(get(p).section, key);
            std::snprintf(out, capacity, "%s", value ? value : fallback);
            return value ? 1 : 0;
        };
        hooks.lookup = [](void* p, const char* key) { return lang::translate(get(p).words, key); };
        hooks.release = [](void* p, DefinitionDocument&) { tdf::document_free(&get(p).document); };
        ai::sim_load_ai_names(list, {slots, strings, 0}, seed, hooks);
    }

    const char* next() {
        if (list.end == list.begin)
            return nullptr;
        if (list.cursor == list.end)
            list.cursor = list.begin;
        const auto ref = slots[list.cursor / sizeof(KingdomsStringObject)].characters;
        list.cursor += sizeof(KingdomsStringObject);
        return ref ? strings[ref / sizeof(ai::AiNameText)].text : "";
    }
};

ComputerNames::ComputerNames() : lists_(std::make_unique<Lists>()) {
}

ComputerNames::~ComputerNames() = default;

void ComputerNames::load(const AssetStore& assets, uint32_t& seed) {
    lists_->load(assets, seed);
}

void ComputerNames::load(
    const AssetStore& assets, uint32_t& seed, const data::languages::TranslationTable& words
) {
    lists_->load(assets, seed, words);
}

const char* ComputerNames::next() {
    return lists_->next();
}

const char* ComputerNames::label(const char* key) const {
    return lists_->label(key);
}

std::string formatted_computer_name(std::string_view format, const char* player, uint8_t seat) {
    namespace rules = oa::ui::team_rules;
    char name[rules::computer_name_bytes + 1]{};
    rules::format_computer_name(name, format, player, seat);
    return name;
}

NameClick click_name(const KingdomsPlayer& seat) noexcept {
    constexpr uint8_t computer = 2;
    if (!seat.occupied)
        return NameClick::seat;
    return seat.status == computer ? NameClick::clear : NameClick::none;
}

uint8_t
next_colour(const KingdomsGame& game, std::span<const KingdomsPlayerInfo> info, size_t slot) {
    std::array<bool, OA_KINGDOMS_PLAYER_COUNT> taken{};
    for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = game.players[i];
        if (netgame::lobby::assigned_seat(seat)) {
            const auto colour = info[seat.player_info - 1].colour;
            if (colour < taken.size())
                taken[colour] = true;
        }
    }
    const auto current = info[game.players[slot].player_info - 1].colour;
    // A new player has no colour yet and takes the first free one.
    uint8_t colour = current < taken.size() ? current : 0;
    for (size_t i = 0; i < taken.size(); ++i) {
        if (colour < taken.size() && !taken[colour])
            return colour;
        colour =
            colour + 1 >= static_cast<int>(taken.size()) ? 0 : static_cast<uint8_t>(colour + 1);
    }
    return current;
}

std::string side_caption(std::string_view name) {
    std::string words(name);
    for (size_t i = 1; i < words.size(); ++i)
        if (words[i] >= 'A' && words[i] <= 'Z')
            words[i] = static_cast<char>(words[i] + ('a' - 'A'));
    return lang::pack_wording(words.c_str());
}

} // namespace oa::kingdoms::ui::screens_skirmish
