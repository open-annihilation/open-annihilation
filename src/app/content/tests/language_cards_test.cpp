// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language step's cards: which languages and packs each game offers,
// what a card says of its download, the note about the catalogue, and the
// card that stays in the middle as the list changes.

#include "oa/app/content/language_cards.hpp"
#include "oa/app/content/settings.hpp"
#include "oa/data/languages.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace content = oa::app::content;
namespace languages = oa::data::languages;
namespace first_run = oa::ui::first_run;
using first_run::CatalogueNote;
using first_run::PackState;

/// The registry the packs come from, in the state given.
content::RegistryView core_prime(bool fetched, bool refreshing, std::string error) {
    content::RegistryView view;
    view.registry.descriptor.id = std::string(content::online_features_registry);
    if (fetched)
        view.catalogue = std::make_shared<const oa::data::catalogue::Catalogue>();
    view.refreshing = refreshing;
    view.last_error = std::move(error);
    return view;
}

/// A first start with no catalogue is still reading one, until the fetch ends.
void the_note_waits_for_the_catalogue() {
    const auto note = [](content::RegistryView view) {
        content::Snapshot snapshot;
        snapshot.registries.push_back(std::move(view));
        return content::language_catalogue_note(&snapshot, true, {});
    };
    OA_CHECK(note(core_prime(false, true, "")) == CatalogueNote::reading);
    OA_CHECK(note(core_prime(false, false, "no answer")) == CatalogueNote::unread);
    OA_CHECK(note(core_prime(false, true, "no answer")) == CatalogueNote::reading);
    OA_CHECK(note(core_prime(true, true, "")) == CatalogueNote::none);
    OA_CHECK(content::language_catalogue_note(nullptr, true, {}) == CatalogueNote::unread);
    // Another registry counts only for the check that names it.
    content::Snapshot other;
    other.registries.push_back(core_prime(true, false, ""));
    other.registries.front().registry.descriptor.id = "ridge";
    OA_CHECK(content::language_catalogue_note(&other, true, {}) == CatalogueNote::unread);
    OA_CHECK(content::language_catalogue_note(&other, true, "ridge") == CatalogueNote::none);
}

content::OfferedLanguage pack(std::string tag, std::string name, languages::TextNeeds needs) {
    return {
        .registry = std::string(content::online_features_registry),
        .tag = std::move(tag),
        .own_name = name,
        .english_name = std::move(name),
        .bytes = 2'000'000,
        .needs = needs
    };
}

const first_run::Card* card_of(const std::vector<first_run::Card>& cards, std::string_view tag) {
    const auto found = std::ranges::find(cards, tag, &first_run::Card::tag);
    return found == cards.end() ? nullptr : &*found;
}

/// Every game is offered the languages this build draws, and has the built-in ones.
void a_game_is_offered_what_it_can_draw() {
    using languages::TextNeeds;
    const std::vector offered{
        pack("xa", "Plain", content::catalogue_needs("game-fonts")),
        pack("xb", "Modern", content::catalogue_needs("modern-fonts")),
        pack("xc", "Shaped", content::catalogue_needs("shaping")),
        pack("xd", "More faces", TextNeeds::more_font_faces),
        pack("en", "English again", TextNeeds::game_fonts)
    };
    const auto cards = content::language_cards({.shown = "en", .offered = offered});
    const auto* english = card_of(cards, "en");
    OA_CHECK(english != nullptr && english->current);
    OA_CHECK(english != nullptr && english->kind == first_run::CardKind::built_in);
    OA_CHECK(std::ranges::count(cards, std::string("en"), &first_run::Card::tag) == 1);
    for (const std::string_view tag : {"de", "fr", "es", "it"})
        OA_CHECK(card_of(cards, tag) != nullptr);
    for (const std::string_view tag : {"xa", "xb"}) {
        const auto* card = card_of(cards, tag);
        OA_CHECK(card != nullptr && card->kind == first_run::CardKind::pack);
        OA_CHECK(card != nullptr && !card->size_text.empty());
    }
    // Only a build that shapes text offers a script that needs it.
    OA_CHECK((card_of(cards, "xc") != nullptr) == languages::meets(TextNeeds::text_shaping));
    OA_CHECK(card_of(cards, "xd") == nullptr);
}

/// A pack's card follows its download, a refusal and a registry out of reach.
void a_card_follows_its_download() {
    const std::vector offered{pack("xa", "Plain", languages::TextNeeds::game_fonts)};
    std::vector<content::DownloadView> queue(1);
    queue.front().target.registry = std::string(content::online_features_registry);
    queue.front().target.key = "xa";
    queue.front().target.size = 2'000'000;
    queue.front().done = 500'000;
    content::LanguageCardFacts facts{.shown = "en", .offered = offered, .queue = queue};
    const auto shown = [&facts] {
        const auto cards = content::language_cards(facts);
        const auto* card = card_of(cards, "xa");
        return card != nullptr ? *card : first_run::Card{};
    };
    queue.front().state = content::DownloadState::downloading;
    OA_CHECK(shown().pack == PackState::downloading);
    OA_CHECK(shown().progress_done * 4 == shown().progress_whole);
    queue.front().state = content::DownloadState::installing;
    OA_CHECK(shown().pack == PackState::checking);
    queue.front().state = content::DownloadState::failed;
    queue.front().failure = content::DownloadFailure::no_space;
    OA_CHECK(shown().pack == PackState::failed && !shown().failure.empty());
    // Asked for again after it failed: the new download is the one that shows.
    auto again = queue.front();
    again.state = content::DownloadState::downloading;
    queue.push_back(again);
    facts.queue = queue;
    OA_CHECK(shown().pack == PackState::downloading);
    queue.pop_back();
    facts.queue = queue;
    // A download of another registry is not this pack's.
    queue.front().target.registry = "elsewhere";
    OA_CHECK(shown().pack != PackState::failed);
    facts.failed_tag = "xa";
    facts.failure = "No room.";
    OA_CHECK(shown().pack == PackState::failed && shown().failure == "No room.");
    // So is one that arrived and that the game then refused.
    queue.front().target.registry = std::string(content::online_features_registry);
    queue.front().state = content::DownloadState::done;
    OA_CHECK(shown().pack == PackState::failed && shown().failure == "No room.");
    facts.offline = true;
    OA_CHECK(shown().pack == PackState::offline);
}

/// Next stores the language the player turned to. On the card the step opened
/// on it stores one only when none is stored yet.
void next_stores_a_language_that_was_chosen() {
    first_run::Session session;
    oa::platform::preferences::Values values;
    const auto open = [&session](std::string_view shown) {
        const std::vector offered{pack("xa", "Plain", languages::TextNeeds::game_fonts)};
        content::show_language_cards(
            session,
            content::language_cards({.shown = shown, .offered = offered}),
            CatalogueNote::none,
            true
        );
    };
    const auto stores = [&] {
        const auto* card = content::language_to_store(session, values);
        return card != nullptr ? card->tag : std::string();
    };
    OA_CHECK(stores().empty());
    open("de");
    OA_CHECK(stores() == "de");
    // The system's language stays the system's, and a language this run does
    // not show stays stored.
    for (const char* stored : {"system", "de", "zh-Hans"}) {
        values["open-annihilation.language"] = stored;
        OA_CHECK(stores().empty());
    }
    session.carousel.selected = 0;
    OA_CHECK(stores() == "en");
    // The last card is a pack that is not installed.
    session.carousel.selected = static_cast<int32_t>(session.model.cards.size()) - 1;
    OA_CHECK(stores().empty());
    // The language in use has no card, so the step opened on the first.
    session = {};
    open("zh-Hans");
    OA_CHECK(stores().empty());
    session.carousel.selected = 1;
    OA_CHECK(stores() == "de");
    values["open-annihilation.language"] = " ";
    session.carousel.selected = 0;
    OA_CHECK(stores() == "en");
}

/// The first cards put the language in use in the middle. Later the card the
/// player turned to stays there, whatever comes before it.
void the_card_in_the_middle_stays() {
    first_run::Session session;
    content::LanguageCardFacts facts{.shown = "fr"};
    OA_CHECK(content::centred_language(session) == nullptr);
    const auto show = [&](bool first) {
        return content::show_language_cards(
            session, content::language_cards(facts), CatalogueNote::none, first
        );
    };
    OA_CHECK(show(true));
    const auto middle = [&session] {
        const auto* card = content::centred_language(session);
        return card != nullptr ? card->tag : std::string();
    };
    OA_CHECK(middle() == "fr");
    OA_CHECK(!show(false));
    const std::vector offered{
        pack("xa", "Plain", languages::TextNeeds::game_fonts),
        pack("xb", "Modern", languages::TextNeeds::modern_fonts)
    };
    facts.offered = offered;
    OA_CHECK(show(false) && middle() == "fr");
    const auto modern = std::ranges::find(session.model.cards, "xb", &first_run::Card::tag);
    session.carousel.selected = static_cast<int32_t>(modern - session.model.cards.begin());
    OA_CHECK(middle() == "xb");
    const std::vector fewer{pack("xb", "Modern", languages::TextNeeds::modern_fonts)};
    facts.offered = fewer;
    OA_CHECK(show(false) && middle() == "xb");
    // Without it, the language in use takes the middle.
    facts.offered = {};
    OA_CHECK(show(false) && middle() == "fr");
}

/// When the catalogue arrives the cards on screen stay where they are, two on
/// each side of the middle one, and the new ones join behind them.
void the_shown_cards_keep_their_places() {
    for (const char* shown : {"en", "de", "it"}) {
        first_run::Session session;
        content::LanguageCardFacts facts{.shown = shown};
        const auto show = [&](bool first) {
            return content::show_language_cards(
                session, content::language_cards(facts), CatalogueNote::none, first
            );
        };
        OA_CHECK(show(true));
        const auto around = [&session] {
            std::vector<std::string> tags;
            const auto count = static_cast<int32_t>(session.model.cards.size());
            for (int32_t at = -2; at <= 2; ++at) {
                const int32_t card = (session.carousel.selected + at + count) % count;
                tags.push_back(session.model.cards[static_cast<std::size_t>(card)].tag);
            }
            return tags;
        };
        const std::vector<std::string> before = around();
        const std::vector offered{
            pack("xa", "One", languages::TextNeeds::game_fonts),
            pack("xb", "Two", languages::TextNeeds::game_fonts),
            pack("xc", "Three", languages::TextNeeds::game_fonts)
        };
        facts.offered = offered;
        OA_CHECK(show(false));
        OA_CHECK(session.model.cards.size() == 8);
        OA_CHECK(around() == before);
        // The next answer of the catalogue changes nothing.
        OA_CHECK(!show(false));
    }
}

/// Both ways Chinese is written are named alike, whatever a catalogue says.
void chinese_is_named_one_way() {
    OA_CHECK(content::language_english_name("zh-Hans", "") == "Chinese (Simplified)");
    OA_CHECK(
        content::language_english_name("zh-Hant", "Traditional Chinese") == "Chinese (Traditional)"
    );
    OA_CHECK(content::language_english_name("nl", "Dutch") == "Dutch");
}

/// Settings lists the packs to download, each with its download, and shows how one it asked for went.
void settings_lists_the_languages_to_download() {
    using State = oa::ui::engine_settings::AvailableLanguage::State;
    std::vector offered{
        pack("xa", "Plain", languages::TextNeeds::game_fonts),
        pack("XA", "Plain again", languages::TextNeeds::game_fonts),
        pack("xd", "More faces", languages::TextNeeds::more_font_faces),
        pack("de", "German again", languages::TextNeeds::game_fonts),
        pack("xb", "Other", languages::TextNeeds::game_fonts)
    };
    offered.back().publisher = "Ridge";
    offered.back().coverage = 0.92;
    const oa::platform::preferences::Values preferences;
    content::LanguageListFacts facts{
        .offered = offered, .preferences = preferences, .draws = [](std::string_view name) {
            return name != "Other";
        }
    };
    oa::ui::engine_settings::Dialog dialog;
    const auto& rows = dialog.available_languages;
    OA_CHECK(content::list_languages_to_download(dialog, facts));
    OA_CHECK(!content::list_languages_to_download(dialog, facts));
    // One row a language, without the built-in one and the one this build cannot draw.
    OA_CHECK(rows.size() == 2 && rows[0].endonym == "Plain" && rows[1].tag == "xb");
    if (rows.size() != 2)
        return;
    OA_CHECK(rows[0].endonym_drawable && !rows[1].endonym_drawable);
    OA_CHECK(rows[0].choosable && rows[0].state == State::offered);
    OA_CHECK(rows[1].aside.find("92%") != std::string::npos);

    // What was asked for waits until the queue names it.
    dialog.download_request = "xb";
    content::show_language_asked(dialog, true, {});
    OA_CHECK(!content::list_languages_to_download(dialog, facts));
    OA_CHECK(rows[0].state == State::offered && rows[1].state == State::waiting);
    content::show_language_asked(dialog, false, "no room");
    OA_CHECK(rows[1].state == State::failed && rows[1].failure == "no room");

    facts.queue.resize(1);
    facts.queue.front().target.registry = std::string(content::online_features_registry);
    facts.queue.front().target.key = "xb";
    facts.queue.front().target.size = 2'000'000;
    facts.queue.front().done = 500'000;
    facts.queue.front().state = content::DownloadState::downloading;
    OA_CHECK(content::list_languages_to_download(dialog, facts));
    OA_CHECK(rows[1].state == State::downloading && rows[1].percent == 25);
    facts.queue.front().state = content::DownloadState::cancelled;
    OA_CHECK(content::list_languages_to_download(dialog, facts));
    OA_CHECK(rows[1].state == State::failed && rows[1].failure == "the download was cancelled");
}

} // namespace

int main() {
    settings_lists_the_languages_to_download();
    the_note_waits_for_the_catalogue();
    a_game_is_offered_what_it_can_draw();
    a_card_follows_its_download();
    the_card_in_the_middle_stays();
    the_shown_cards_keep_their_places();
    chinese_is_named_one_way();
    next_stores_a_language_that_was_chosen();
    return oa::test::check_exit_status();
}
