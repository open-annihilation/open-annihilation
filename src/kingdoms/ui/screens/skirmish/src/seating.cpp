// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/ui/language.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {

namespace ai = sim::ai::knowledge;
namespace lang = data::languages;
namespace tdf = formats::tdf;
using data::tdf::reader::DefinitionDocument;

} // namespace

/// Stores the numbered names in their shuffled order.
struct ComputerNames::Lists {
    ai::AiNameList list{};
    std::vector<KingdomsStringObject> slots{};
    std::vector<ai::AiNameText> strings{};
    lang::TranslationTable language{};
    tdf::Document document{};
    const tdf::Block* section{};
    std::optional<AssetData> file{};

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
        ai::AiNameHooks hooks{};
        hooks.context = this;
        hooks.variant = [](void*) -> const char* { return nullptr; };
        hooks.build_path = [](void*,
                              const char*,
                              std::span<char> path,
                              const char* folder,
                              const char* stem,
                              const char* suffix) {
            std::snprintf(path.data(), path.size(), "%s/%s.%s", folder, stem, suffix);
        };
        hooks.file.context = this;
        hooks.file.open_archived = [](void* p, const char* path) -> void* {
            auto& n = get(p);
            return n.file && std::string_view(path) == "GameData/AINames.tdf" ? &*n.file : nullptr;
        };
        hooks.file.file_size = [](void*, void* f) {
            return static_cast<int32_t>(static_cast<AssetData*>(f)->bytes.size());
        };
        hooks.file.seek = [](void*, void*, int32_t) {};
        hooks.file.read = [](void*, void* f, void* target, int32_t size) {
            std::memcpy(
                target, static_cast<AssetData*>(f)->bytes.data(), static_cast<size_t>(size)
            );
            return size;
        };
        hooks.file.file_flag = [](void*, void* f) {
            return static_cast<AssetData*>(f)->archived ? 1 : 0;
        };
        hooks.file.describe =
            [](void* p, DefinitionDocument&, void* bytes, int32_t size, int32_t flag, const char*) {
                auto& n = get(p);
                (void)tdf::parse_text(
                    &n.document,
                    static_cast<const char*>(bytes),
                    static_cast<uint32_t>(size),
                    flag != 0,
                    nullptr
                );
            };
        hooks.file.close = [](void* p, void*) { get(p).file.reset(); };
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
        hooks.lookup = [](void* p, const char* key) { return get(p).label(key); };
        hooks.release = [](void* p, DefinitionDocument&) { tdf::document_free(&get(p).document); };

        // Each numbered key needs at least a name, an equals sign and a semicolon.
        file = assets.read_if_present("GameData/AINames.tdf");
        if (!file || file->bytes.size() > tdf::max_input_bytes)
            return;
        constexpr size_t shortest_key = sizeof("Name0=;") - 1;
        const auto count = file->bytes.size() / shortest_key;
        slots.resize(count);
        strings.resize(count);
        list.limit = static_cast<oa_ref32>(count * sizeof(KingdomsStringObject));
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

const char* ComputerNames::next() {
    return lists_->next();
}

const char* ComputerNames::label(const char* key) const {
    return lists_->label(key);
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
    uint8_t colour = current;
    for (size_t i = 0; i < taken.size(); ++i) {
        if (colour < taken.size() && !taken[colour])
            return colour;
        colour =
            colour + 1 >= static_cast<int>(taken.size()) ? 0 : static_cast<uint8_t>(colour + 1);
    }
    return current;
}

} // namespace oa::kingdoms::ui::screens_skirmish
