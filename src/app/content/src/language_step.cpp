// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/language_step.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace oa::app::content {

namespace first_run = ui::first_run;
namespace languages = data::languages;

namespace {

/// Tells whether the game can show a language now.
bool can_show(std::string_view tag) {
    const languages::Language* const known = languages::find_by_tag(tag);
    return known != nullptr && languages::playable(*known);
}

} // namespace

bool queue_language(
    const Service& service,
    Downloads& downloads,
    std::string_view tag,
    const InstallIdSource& install_id,
    std::string& why
) {
    why = "the catalogue has no such package";
    const std::shared_ptr<const Snapshot> catalogues = service.snapshot();
    if (!catalogues)
        return false;
    const auto offered = offered_languages(*catalogues);
    const auto pack = std::ranges::find(offered, tag, &OfferedLanguage::tag);
    return pack != offered.end() &&
           queue_package(
               service, downloads, pack->registry, tag, DownloadReason::install, install_id, &why
           )
               .has_value();
}

std::string_view LanguageStep::check_registry() const {
    return host_.checking && host_.checking() ? language_check_registry : std::string_view{};
}

std::optional<DownloadView> LanguageStep::download_of(std::string_view tag) const {
    const Downloads* const downloads = host_.downloads();
    if (downloads == nullptr)
        return std::nullopt;
    const auto queue = downloads->view();
    const auto* const item =
        language_download({.queue = queue, .check_registry = check_registry()}, tag);
    return item != nullptr ? std::optional(*item) : std::nullopt;
}

void LanguageStep::follow() {
    if (wanted_.empty())
        return;
    if (host_.read_installed) {
        const auto item = download_of(wanted_);
        if (!item || item->state != DownloadState::done)
            return;
        host_.read_installed();
        if (!can_show(wanted_)) {
            refuse(std::exchange(wanted_, {}), failure_text(DownloadFailure::install_failed));
            return;
        }
    } else if (!can_show(wanted_)) {
        return;
    }
    host_.show(std::exchange(wanted_, {}));
}

LanguageStepView LanguageStep::view(const LanguageStepFacts& facts) const {
    const std::string_view check = check_registry();
    const auto note = language_catalogue_note(
        facts.catalogues, language_downloads_on(facts.catalogues, facts.preferences), check
    );
    const Downloads* const downloads = host_.downloads();
    const auto queue = downloads != nullptr ? downloads->view() : std::vector<DownloadView>{};
    return {
        .cards = language_cards(
            {.shown = facts.shown,
             .offered = facts.offered,
             .queue = queue,
             .check_registry = check,
             .failed_tag = refused_,
             .failure = refusal_,
             .offline = first_run::packs_offline(note)}
        ),
        .note = note
    };
}

void LanguageStep::pick(const first_run::Card& card) {
    // Showing a language may make the cards anew.
    const std::string tag = card.tag;
    if (can_show(tag)) {
        host_.show(tag);
        return;
    }
    forget_refusal();
    get(tag);
}

void LanguageStep::cancel(const first_run::Session& session) {
    const first_run::Card* const card = centred_language(session);
    if (card == nullptr)
        return;
    if (wanted_ == card->tag)
        wanted_.clear();
    if (const auto item = download_of(card->tag))
        host_.downloads()->cancel(item->item);
}

void LanguageStep::retry(const first_run::Session& session) {
    const first_run::Card* const card = centred_language(session);
    if (card == nullptr)
        return;
    const std::string tag = card->tag;
    forget_refusal();
    const auto item = download_of(tag);
    if (item && (item->state == DownloadState::failed || item->state == DownloadState::cancelled)) {
        wanted_ = tag;
        host_.downloads()->retry(item->item);
        return;
    }
    get(tag);
}

void LanguageStep::forget_refusal() {
    refused_.clear();
    refusal_.clear();
}

void LanguageStep::get(const std::string& tag) {
    std::string why;
    if (host_.queue(tag, why))
        wanted_ = tag;
    else
        refuse(tag, why);
}

void LanguageStep::refuse(std::string tag, std::string_view why) {
    refused_ = std::move(tag);
    refusal_ = std::string(languages::interface_text(why));
}

} // namespace oa::app::content
