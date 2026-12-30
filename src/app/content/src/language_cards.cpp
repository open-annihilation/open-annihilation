// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/language_cards.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/kit/components_more.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <utility>

namespace oa::app::content {

namespace first_run = ui::first_run;
namespace languages = data::languages;
namespace settings = ui::engine_settings;

namespace {

/// The progress bar's whole, so a large pack never narrows into a byte count.
constexpr int32_t progress_whole = 1000;

/// Tells whether two language tags match.
bool same_tag(std::string_view tag, std::string_view other) noexcept {
    return settings::language_notice_same_tag(tag, other);
}

/// Tells whether the language step reads a registry.
///
/// @param id the registry's id
/// @param check_registry a check's own registry; empty for players
/// @return true for the registry of the language packs and the check's
bool reads_registry(std::string_view id, std::string_view check_registry) noexcept {
    return id == online_features_registry || (!check_registry.empty() && id == check_registry);
}

/// The packs a catalogue names in another form than the engine's own
/// languages, which put the way a language is written behind its name.
struct WrittenForm {
    std::string_view tag{};
    std::string_view english_name{};
};

constexpr WrittenForm written_forms[]{
    {"zh-Hans", "Chinese (Simplified)"},
    {"zh-Hant", "Chinese (Traditional)"},
};

/// Fills one card from a language the engine knows.
first_run::Card
card_from(const languages::Language& language, first_run::CardKind kind, std::string_view shown) {
    first_run::Card card;
    card.tag = std::string(language.tag);
    card.own_name = std::string(language.endonym);
    card.english_name = language_english_name(language.tag, language.english_name);
    card.kind = kind;
    card.current = same_tag(card.tag, shown);
    return card;
}

/// Scales a download into the card's progress bar.
void set_progress(first_run::Card& card, uint64_t done, uint64_t size) {
    card.progress_done_text = settings::download_size_text(done);
    card.progress_size_text = settings::download_size_text(size);
    if (size == 0)
        return;
    const double share = std::min(static_cast<double>(done) / static_cast<double>(size), 1.0);
    card.progress_done = static_cast<int32_t>(std::lround(share * progress_whole));
    card.progress_whole = progress_whole;
}

/// Puts a queued pack's state on its card.
void show_download(first_run::Card& card, const DownloadView& item) {
    switch (item.state) {
    case DownloadState::waiting:
    case DownloadState::asking:
    case DownloadState::challenge:
    case DownloadState::downloading:
    case DownloadState::paused_for_match:
        card.pack = first_run::PackState::downloading;
        set_progress(card, item.done, item.target.size);
        break;
    case DownloadState::verifying:
    case DownloadState::handing_over:
    case DownloadState::installing:
    case DownloadState::done:
        card.pack = first_run::PackState::checking;
        break;
    case DownloadState::failed:
    case DownloadState::cancelled:
        card.pack = first_run::PackState::failed;
        card.failure = std::string(languages::interface_text(failure_text(item.failure)));
        break;
    }
}

/// Returns how much of a download has arrived, from 0 to 100, rounded down.
uint8_t download_percent(uint64_t done, uint64_t size) noexcept {
    if (size == 0)
        return 0;
    if (done >= size)
        return 100;
    // A catalogue's size is at most 2^32, and done is below it, so this fits.
    return static_cast<uint8_t>(done * 100 / size);
}

/// Returns what Settings' Language field shows for a queued pack.
settings::AvailableLanguage::State settings_state(DownloadState download) {
    switch (download) {
    case DownloadState::waiting:
    case DownloadState::asking:
    case DownloadState::challenge:
    case DownloadState::paused_for_match:
        return settings::AvailableLanguage::State::waiting;
    case DownloadState::downloading:
    case DownloadState::verifying:
        return settings::AvailableLanguage::State::downloading;
    case DownloadState::handing_over:
    case DownloadState::installing:
    case DownloadState::done:
        return settings::AvailableLanguage::State::installing;
    case DownloadState::failed:
    case DownloadState::cancelled:
        return settings::AvailableLanguage::State::failed;
    }
    return settings::AvailableLanguage::State::offered;
}

/// Returns why a queued pack failed, as the Language page's hint shows it.
std::string settings_failure(const DownloadView& item) {
    if (item.failure != DownloadFailure::none)
        return failure_text(item.failure);
    if (!item.detail.empty())
        return item.detail;
    if (item.state == DownloadState::cancelled)
        return "the download was cancelled";
    return "the download failed";
}

/// Tells whether Settings would draw two of its packs alike.
bool same_row(const settings::AvailableLanguage& left, const settings::AvailableLanguage& right) {
    return left.tag == right.tag && left.endonym == right.endonym &&
           left.english_name == right.english_name && left.aside == right.aside &&
           left.endonym_drawable == right.endonym_drawable && left.choosable == right.choosable &&
           left.state == right.state && left.percent == right.percent &&
           left.failure == right.failure;
}

/// Tells whether the game can show a language already.
bool shows_already(std::string_view tag) noexcept {
    const languages::Language* const known = languages::find_by_tag(tag);
    return known != nullptr && languages::playable(*known);
}

} // namespace

languages::TextNeeds catalogue_needs(std::string_view needs) noexcept {
    if (needs == "game-fonts")
        return languages::TextNeeds::game_fonts;
    if (needs == "shaping")
        return languages::TextNeeds::text_shaping;
    return languages::TextNeeds::modern_fonts;
}

std::string language_english_name(std::string_view tag, std::string_view named) {
    for (const WrittenForm& form : written_forms) {
        if (same_tag(tag, form.tag))
            return std::string(form.english_name);
    }
    if (!named.empty())
        return std::string(named);
    const languages::Language* known = languages::find_by_tag(tag);
    return std::string(
        known != nullptr && !known->english_name.empty() ? known->english_name : tag
    );
}

std::vector<OfferedLanguage> offered_languages(const Snapshot& catalogues) {
    std::vector<OfferedLanguage> offered;
    for (const Entry& listed : catalogues.entries) {
        if (listed.package == nullptr || listed.package->kind != data::catalogue::Kind::oalang ||
            listed.package->id.empty())
            continue;
        const data::catalogue::Package& package = *listed.package;
        offered.push_back(
            {.registry = listed.registry,
             .tag = package.id,
             .own_name = package.name,
             .english_name = language_english_name(package.id, package.english_name),
             .bytes = package.size,
             .needs = catalogue_needs(package.needs),
             .reviewed = listed.reviewed,
             .publisher = package.publisher,
             .coverage = package.coverage}
        );
    }
    return offered;
}

bool language_downloads_on(
    const Snapshot* catalogues,
    const platform::preferences::Values& values,
    std::string_view registry
) {
    if (catalogues == nullptr)
        return true;
    if (registry.empty())
        registry = online_features_registry;
    for (const RegistryView& listed : catalogues->registries) {
        const auto& descriptor = listed.registry.descriptor;
        if (descriptor.id == registry)
            return descriptor.install_id != data::registry::InstallIdUse::required ||
                   read_install_id(values, registry).state != InstallIdState::off;
    }
    return true;
}

first_run::CatalogueNote
language_catalogue_note(const Snapshot* catalogues, bool online, std::string_view check_registry) {
    bool readable = false;
    bool reading = false;
    if (catalogues != nullptr) {
        for (const RegistryView& listed : catalogues->registries) {
            if (!reads_registry(listed.registry.descriptor.id, check_registry))
                continue;
            readable = readable || (listed.catalogue != nullptr && listed.last_error.empty());
            reading = reading || listed.refreshing;
        }
    }
    return first_run::catalogue_note(online, readable, reading);
}

const DownloadView* language_download(const LanguageCardFacts& facts, std::string_view tag) {
    const DownloadView* newest = nullptr;
    for (const DownloadView& queued : facts.queue)
        if (reads_registry(queued.target.registry, facts.check_registry) &&
            same_tag(queued.target.key, tag))
            newest = &queued;
    return newest;
}

std::vector<first_run::Card> language_cards(const LanguageCardFacts& facts) {
    std::vector<first_run::Card> cards;
    const auto add_known = [&](languages::Source source, first_run::CardKind kind) {
        for (const languages::Language* language : languages::known_languages()) {
            if (language == nullptr || language->source != source)
                continue;
            if (source == languages::Source::installed && !languages::playable(*language))
                continue;
            cards.push_back(card_from(*language, kind, facts.shown));
        }
    };
    add_known(languages::Source::built_in, first_run::CardKind::built_in);
    add_known(languages::Source::installed, first_run::CardKind::installed);
    for (const OfferedLanguage& pack : facts.offered) {
        if (!reads_registry(pack.registry, facts.check_registry) || !languages::meets(pack.needs))
            continue;
        if (shows_already(pack.tag) ||
            std::ranges::any_of(cards, [&pack](const first_run::Card& card) {
                return same_tag(card.tag, pack.tag);
            }))
            continue;
        first_run::Card card;
        card.tag = pack.tag;
        card.own_name = pack.own_name.empty() ? pack.english_name : pack.own_name;
        card.english_name = pack.english_name;
        card.kind = first_run::CardKind::pack;
        card.current = same_tag(card.tag, facts.shown);
        card.size_text = settings::download_size_text(pack.bytes);
        if (facts.offline) {
            card.pack = first_run::PackState::offline;
        } else if (same_tag(facts.failed_tag, card.tag)) {
            card.pack = first_run::PackState::failed;
            card.failure = std::string(facts.failure);
        } else if (const DownloadView* item = language_download(facts, card.tag)) {
            show_download(card, *item);
        }
        cards.push_back(std::move(card));
    }
    return cards;
}

bool same_language_cards(
    std::span<const first_run::Card> earlier, std::span<const first_run::Card> later
) {
    return std::ranges::equal(
        earlier, later, [](const first_run::Card& left, const first_run::Card& right) {
            return left.tag == right.tag && left.own_name == right.own_name &&
                   left.english_name == right.english_name && left.kind == right.kind &&
                   left.pack == right.pack && left.current == right.current &&
                   left.size_text == right.size_text &&
                   left.progress_done_text == right.progress_done_text &&
                   left.progress_size_text == right.progress_size_text &&
                   left.progress_done == right.progress_done &&
                   left.progress_whole == right.progress_whole && left.failure == right.failure;
        }
    );
}

const first_run::Card* centred_language(const first_run::Session& session) noexcept {
    const auto& cards = session.model.cards;
    const int32_t selected = session.carousel.selected;
    return selected >= 0 && static_cast<std::size_t>(selected) < cards.size()
               ? &cards[static_cast<std::size_t>(selected)]
               : nullptr;
}

bool list_languages_to_download(settings::Dialog& dialog, const LanguageListFacts& facts) {
    std::vector<settings::AvailableLanguage> rows;
    rows.reserve(facts.offered.size());
    for (const OfferedLanguage& pack : facts.offered) {
        const auto same_language = [&pack](const settings::AvailableLanguage& row) {
            return same_tag(row.tag, pack.tag);
        };
        if (shows_already(pack.tag) || !languages::meets(pack.needs) ||
            std::ranges::any_of(rows, same_language))
            continue;
        settings::AvailableLanguage row;
        row.tag = pack.tag;
        row.endonym = pack.own_name;
        row.english_name = pack.english_name;
        row.endonym_drawable = facts.draws(pack.own_name);
        // A catalogue that has not been read yet still offers the pack. One
        // the snapshot does not list can be chosen: a check's registry.
        row.choosable = language_downloads_on(facts.catalogues, facts.preferences, pack.registry);
        row.aside = settings::language_download_aside(
            pack.reviewed, pack.publisher, pack.coverage, pack.bytes, row.choosable
        );
        const DownloadView* matched = nullptr;
        for (const DownloadView& item : facts.queue)
            if (item.target.registry == pack.registry && same_tag(item.target.key, pack.tag))
                matched = &item;
        if (matched != nullptr) {
            row.state = settings_state(matched->state);
            if (row.state == settings::AvailableLanguage::State::downloading)
                row.percent = download_percent(matched->done, matched->target.size);
            else if (row.state == settings::AvailableLanguage::State::failed)
                row.failure = settings_failure(*matched);
        } else if (
            const auto old = std::ranges::find_if(dialog.available_languages, same_language);
            old != dialog.available_languages.end()
        ) {
            row.state = old->state;
            row.percent = old->percent;
            row.failure = old->failure;
        }
        rows.push_back(std::move(row));
    }
    if (std::ranges::equal(rows, dialog.available_languages, same_row))
        return false;
    dialog.available_languages = std::move(rows);
    return true;
}

void show_language_asked(settings::Dialog& dialog, bool queued, std::string failure) {
    const auto asked = std::ranges::find(
        dialog.available_languages, dialog.download_request, &settings::AvailableLanguage::tag
    );
    if (asked == dialog.available_languages.end())
        return;
    asked->state = queued ? settings::AvailableLanguage::State::waiting
                          : settings::AvailableLanguage::State::failed;
    if (queued)
        asked->percent = 0;
    asked->failure = queued ? std::string{} : std::move(failure);
}

std::vector<first_run::Card> cards_in_place(
    std::span<const first_run::Card> shown, int32_t middle, std::vector<first_run::Card> cards
) {
    if (shown.empty())
        return cards;
    std::vector<first_run::Card> placed;
    placed.reserve(cards.size());
    const auto take = [&](std::string_view tag) {
        const auto found = std::ranges::find_if(cards, [&tag](const first_run::Card& card) {
            return same_tag(card.tag, tag);
        });
        if (found == cards.end())
            return;
        placed.push_back(std::move(*found));
        cards.erase(found);
    };
    // The cards the step draws on the middle one's right stay on its right,
    // and the new ones begin after them.
    const auto count = static_cast<int32_t>(shown.size());
    const int32_t right = std::min(ui::kit::carousel_visible_side, count / 2);
    const int32_t last = (std::clamp(middle, int32_t{0}, count - 1) + right) % count;
    std::size_t join = 0;
    for (int32_t at = 0; at < count; ++at) {
        take(shown[static_cast<std::size_t>(at)].tag);
        if (at == last)
            join = placed.size();
    }
    placed.insert(
        placed.begin() + static_cast<std::ptrdiff_t>(join),
        std::make_move_iterator(cards.begin()),
        std::make_move_iterator(cards.end())
    );
    return placed;
}

const first_run::Card*
language_to_store(const first_run::Session& session, const platform::preferences::Values& values) {
    const auto& cards = session.model.cards;
    const first_run::Card* const card = centred_language(session);
    if (card == nullptr || card->kind == first_run::CardKind::pack)
        return nullptr;
    const bool in_use = std::ranges::any_of(cards, &first_run::Card::current);
    const bool opened_on = in_use ? card->current : card == &cards.front();
    const auto stored = values.find(std::string(settings::key::language));
    const bool answered =
        stored != values.end() && !settings::language_notice_trim(stored->second).empty();
    return opened_on && answered ? nullptr : card;
}

bool show_language_cards(
    first_run::Session& session,
    std::vector<first_run::Card> cards,
    first_run::CatalogueNote note,
    bool first
) {
    if (!first)
        cards = cards_in_place(session.model.cards, session.carousel.selected, std::move(cards));
    if (!first && note == session.model.catalogue &&
        same_language_cards(cards, session.model.cards))
        return false;
    const first_run::Card* const before = centred_language(session);
    const std::string kept = before != nullptr ? before->tag : std::string();
    auto chosen = std::ranges::find_if(cards, [&kept](const first_run::Card& card) {
        return !kept.empty() && same_tag(card.tag, kept);
    });
    if (chosen == cards.end())
        chosen = std::ranges::find_if(cards, &first_run::Card::current);
    const auto middle =
        chosen == cards.end() ? int32_t{0} : static_cast<int32_t>(chosen - cards.begin());
    const bool snap = first || middle != session.carousel.selected ||
                      session.carousel.count != static_cast<int32_t>(cards.size());
    session.model.cards = std::move(cards);
    session.model.catalogue = note;
    session.carousel.selected = middle;
    first_run::bind(session);
    if (snap)
        ui::kit::carousel_settle(session.carousel);
    return true;
}

} // namespace oa::app::content
