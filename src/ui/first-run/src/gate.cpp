// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether the first-run setup shows, and the words a stage line uses for a step.

#include "oa/ui/first_run/first_run.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::first_run {

bool welcome_done(const std::map<std::string, std::string>& values) {
    constexpr std::string_view blank = " \t\r\n";
    return std::ranges::any_of(
        oa::platform::known_games(), [&](const oa::platform::GameIdentity* game) {
            const auto found = values.find(std::string(game->first_run_preference));
            if (found == values.end())
                return false;
            std::string_view word = found->second;
            word.remove_prefix(std::min(word.find_first_not_of(blank), word.size()));
            word = word.substr(0, word.find_last_not_of(blank) + 1);
            return word == preference_done;
        }
    );
}

void forget_welcome(std::map<std::string, std::string>& values) {
    for (const oa::platform::GameIdentity* game : oa::platform::known_games())
        values.erase(std::string(game->first_run_preference));
}

Hold decide(const GateFacts& facts) noexcept {
    if (facts.force)
        return Hold::show;
    if (facts.done)
        return Hold::done;
    if (facts.headless_check)
        return Hold::headless_check;
    if (facts.preferences_file)
        return Hold::preferences_file;
    if (facts.benchmark)
        return Hold::benchmark;
    if (facts.stage)
        return Hold::stage;
    if (facts.fark)
        return Hold::fark;
    if (facts.unattended)
        return Hold::unattended;
    return Hold::show;
}

std::string_view hold_reason(Hold hold) noexcept {
    switch (hold) {
    case Hold::show:
        return {};
    case Hold::done:
        return "done";
    case Hold::headless_check:
        return "headless check";
    case Hold::preferences_file:
        return "preferences file";
    case Hold::benchmark:
        return "benchmark";
    case Hold::stage:
        return "stage";
    case Hold::fark:
        return "fark";
    case Hold::unattended:
        return "unattended";
    }
    return {};
}

std::string_view step_token(Step step) noexcept {
    switch (step) {
    case Step::language:
        return "language";
    case Step::game:
        return "game";
    case Step::copying:
        return "copying";
    case Step::online:
        return "online";
    case Step::buttons:
        return "buttons";
    }
    return "language";
}

std::optional<Step> step_named(std::string_view token) noexcept {
    if (token == "language")
        return Step::language;
    if (token == "game")
        return Step::game;
    if (token == "copying")
        return Step::copying;
    if (token == "online")
        return Step::online;
    if (token == "buttons")
        return Step::buttons;
    return std::nullopt;
}

namespace {

/// The steps of a walk, in order.
///
/// @param walk which walk
/// @return the steps
std::span<const Step> steps_of(Walk walk) noexcept {
    static constexpr std::array welcome{Step::language, Step::online, Step::buttons};
    static constexpr std::array setup{
        Step::language, Step::game, Step::copying, Step::online, Step::buttons
    };
    static constexpr std::array install{Step::game, Step::copying};
    static constexpr std::array located{Step::online, Step::buttons};
    switch (walk) {
    case Walk::welcome:
        return welcome;
    case Walk::setup:
        return setup;
    case Walk::install:
        return install;
    case Walk::located:
        return located;
    }
    return welcome;
}

} // namespace

std::optional<Step> step_before(Step step, Walk walk) noexcept {
    const auto steps = steps_of(walk);
    const auto at = std::ranges::find(steps, step);
    if (at == steps.end() || at == steps.begin())
        return std::nullopt;
    return *std::prev(at);
}

std::optional<Step> step_after(Step step, Walk walk) noexcept {
    const auto steps = steps_of(walk);
    const auto at = std::ranges::find(steps, step);
    if (at == steps.end() || std::next(at) == steps.end())
        return std::nullopt;
    return *std::next(at);
}

StepPlace step_place(Step step, Walk walk) noexcept {
    if (walk == Walk::welcome) {
        switch (step) {
        case Step::online:
            return {2, 3, "ONLINE"};
        case Step::buttons:
            return {3, 3, "THE MAIN MENU"};
        case Step::language:
        case Step::game:
        case Step::copying:
            return {1, 3, "WELCOME"};
        }
    }
    if (walk == Walk::install && step == Step::game)
        return {1, 2, "THE GAME"};
    if (walk == Walk::install && step == Step::copying)
        return {2, 2, "COPYING"};
    // The copy belongs to the game step: a game played from its own folder
    // has none, and the count is the same either way.
    switch (step) {
    case Step::language:
        return {1, 4, "LANGUAGE"};
    case Step::game:
        return {2, 4, "THE GAME"};
    case Step::copying:
        return {2, 4, "COPYING"};
    case Step::online:
        return {3, 4, "ONLINE"};
    case Step::buttons:
        return {4, 4, "THE MAIN MENU"};
    }
    return {1, 3, "WELCOME"};
}

std::size_t offered_games(const Model& model) noexcept {
    std::size_t count = 0;
    for (const GameOffer& offer : model.games)
        count += offer.offered ? 1U : 0U;
    return count;
}

void choose_how(GameOffer& offer, How how) noexcept {
    offer.how = how;
    offer.ticked = how != How::not_now;
}

void tick(GameOffer& offer, bool ticked) noexcept {
    if (!ticked)
        choose_how(offer, How::not_now);
    else if (offer.folder.empty() && !offer.sources.empty())
        choose_how(offer, How::copy);
    else
        choose_how(offer, How::locate);
}

bool offer_ready(const GameOffer& offer) noexcept {
    switch (offer.how) {
    case How::locate:
        return !offer.folder.empty();
    case How::copy:
        return offer.source >= 0 && offer.source < static_cast<int32_t>(offer.sources.size());
    case How::demo:
        return offer.demo_ready;
    case How::not_now:
        break;
    }
    return false;
}

bool games_ready(const Model& model) noexcept {
    bool any = false;
    for (const GameOffer& offer : model.games) {
        if (!offer.offered || !offer.ticked)
            continue;
        if (!offer_ready(offer))
            return false;
        any = true;
    }
    return any;
}

bool copy_failed(const CopyView& copy) noexcept {
    return !copy.running && !copy.paused && !copy.checked && copy.changed.empty() &&
           !copy.verdict.empty();
}

CatalogueNote catalogue_note(bool online, bool readable, bool reading) noexcept {
    if (!online)
        return CatalogueNote::downloads_off;
    if (readable)
        return CatalogueNote::none;
    return reading ? CatalogueNote::reading : CatalogueNote::unread;
}

bool packs_offline(CatalogueNote note) noexcept {
    return note == CatalogueNote::unread || note == CatalogueNote::downloads_off;
}

bool download_busy(const Model& model) noexcept {
    for (const Card& card : model.cards) {
        if (card.kind != CardKind::pack)
            continue;
        if (card.pack == PackState::downloading || card.pack == PackState::checking)
            return true;
    }
    return false;
}

void bind(Session& session) noexcept {
    const int32_t count = static_cast<int32_t>(session.model.cards.size());
    session.carousel.count = count;
    if (count <= 0) {
        session.carousel.selected = 0;
        return;
    }
    if (session.carousel.selected < 0)
        session.carousel.selected = 0;
    if (session.carousel.selected >= count)
        session.carousel.selected = count - 1;
}

} // namespace oa::ui::first_run
