// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The questions about the mod the game plays, written from the patterns in
// text.hpp.
#include "oa/ui/library/mod_questions.hpp"

#include "oa/data/content_bundles.hpp"
#include "oa/ui/library/text.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace oa::ui::library {
namespace {

/// Returns the name Games lists a game under.
[[nodiscard]] std::string_view game_name_of(GameSlot game) {
    switch (game) {
    case GameSlot::totala_demo:
        return words::game_totala_demo;
    case GameSlot::kingdoms:
        return words::game_kingdoms;
    case GameSlot::kingdoms_demo:
        return words::game_kingdoms_demo;
    case GameSlot::totala:
        break;
    }
    return words::active_game_name;
}

} // namespace

oa::ui::kit::Question switch_game_question(const Library& library, GameSlot target) {
    const auto& rows = library.inputs.games.rows;
    const bool from_kingdoms = rows[static_cast<std::size_t>(GameSlot::kingdoms)].playing ||
                               rows[static_cast<std::size_t>(GameSlot::kingdoms_demo)].playing;
    return switch_game_question(target, from_kingdoms, library.text);
}

oa::ui::kit::Question
switch_game_question(GameSlot target, bool from_kingdoms, const TextHooks& text) {
    oa::ui::kit::Question asked;
    asked.word = "game-switch";
    if (target == GameSlot::totala && from_kingdoms) {
        asked.title = shown(text, "Switch to Total Annihilation?");
        asked.lead = shown(
            text,
            "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its own "
            "settings, saved games and recordings."
        );
    } else if (target == GameSlot::kingdoms && !from_kingdoms) {
        asked.title = shown(text, "Switch to Total Annihilation: Kingdoms?");
        asked.lead = shown(
            text,
            "Total Annihilation closes. Total Annihilation: Kingdoms starts at its main menu. Each "
            "game keeps its own settings, saved games and recordings."
        );
    } else {
        // A small window cuts a long title, so the name stands under a short one.
        asked.title = shown(text, words::game_play);
        const auto name = shown(text, game_name_of(target));
        if (target == GameSlot::totala_demo || target == GameSlot::kingdoms_demo)
            asked.lead = filled(text, words::game_start_demo, {{"demo", name}});
        else
            asked.lead = name;
    }
    asked.buttons = {
        {std::string(shown(text, words::action_cancel)), false, "cancel"},
        {std::string(shown(text, words::game_play)), true, "play"}
    };
    asked.primary_button = 1;
    asked.marked = asked.cancel_button;
    return asked;
}

oa::ui::kit::Question switch_off_question(const TextHooks& text) {
    oa::ui::kit::Question question;
    question.title = shown(text, words::switch_title);
    const std::string no_mod(shown(text, words::no_mod));
    question.paragraphs.push_back({filled(text, words::switch_ask, {{"title", no_mod}}), false});
    question.buttons.push_back(
        {std::string(shown(text, words::action_cancel)), false, std::string(cancel_button_id)}
    );
    question.buttons.push_back(
        {std::string(shown(text, words::action_switch)), true, std::string(switch_button_id)}
    );
    question.cancel_button = 0;
    question.primary_button = 1;
    question.marked = 0;
    return question;
}

oa::ui::kit::Question switch_refused_note(std::string_view reason, const TextHooks& text) {
    oa::ui::kit::Question question;
    question.title = shown(text, words::switch_title);
    question.paragraphs.push_back({std::string(reason), false});
    question.buttons.push_back(
        {std::string(shown(text, words::action_ok)), true, std::string(ok_button_id)}
    );
    question.cancel_button = 0;
    question.primary_button = 0;
    question.marked = 0;
    return question;
}

namespace {

/// Returns the name a bundle shows, in the language shown. An unknown id is
/// shown as itself.
///
/// @param text how texts are looked up
/// @param id the bundle id
/// @return the name
std::string bundle_name(const TextHooks& text, std::string_view id) {
    const oa::data::content_bundles::Bundle* bundle = oa::data::content_bundles::find_bundle(id);
    if (bundle == nullptr)
        return std::string(id);
    return std::string(shown(text, bundle->english_name));
}

} // namespace

oa::ui::kit::Question expansion_off_question(const Library& library) {
    const TextHooks& text = library.text;
    const std::string pressed = bundle_name(text, library.content.ask_id);
    oa::ui::kit::Question question;
    question.title = filled(text, words::expansion_off_title, {{"name", pressed}});
    for (const std::string& id : library.content.turned_off) {
        const std::string name = bundle_name(text, id);
        question.paragraphs.push_back(
            {filled(text, words::expansion_off_too, {{"name", name}, {"need", pressed}}), false}
        );
    }
    const ActiveSetup setup = active_setup(library);
    question.paragraphs.push_back(
        {filled(text, words::expansion_off_mod, {{"mod", setup.mod_name}, {"name", pressed}}),
         false}
    );
    question.paragraphs.push_back(
        {filled(text, words::expansion_off_maps, {{"name", pressed}}), false}
    );
    question.buttons.push_back(
        {std::string(shown(text, words::action_cancel)), false, std::string(cancel_button_id)}
    );
    question.buttons.push_back(
        {std::string(shown(text, words::action_turn_off)), true, std::string(turn_off_button_id)}
    );
    question.cancel_button = 0;
    question.primary_button = 1;
    question.marked = 0;
    return question;
}

oa::ui::kit::Question roll_back_question(
    std::string_view title,
    std::string_view from,
    std::string_view to,
    bool playing,
    const TextHooks& text
) {
    oa::ui::kit::Question question;
    question.title = shown(text, words::roll_back_title);
    std::string asked =
        filled(text, words::roll_back_ask, {{"title", title}, {"from", from}, {"to", to}});
    if (playing)
        asked += " " + std::string(shown(text, words::roll_back_reload));
    question.paragraphs.push_back({std::move(asked), false});
    question.buttons.push_back(
        {std::string(shown(text, words::action_cancel)), false, std::string(cancel_button_id)}
    );
    question.buttons.push_back(
        {std::string(shown(text, words::action_roll_back)), true, std::string(roll_back_button_id)}
    );
    question.cancel_button = 0;
    question.primary_button = 1;
    question.marked = 0;
    return question;
}

} // namespace oa::ui::library
