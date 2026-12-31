// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's entries built from its inputs, browsing, each tab's filter
// and the filters' counts, selection, what the details and the footer say
// about the entries, and what the Active tab says of the player's setup.
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/replays.hpp"

#include "oa/data/content_bundles.hpp"
#include "oa/data/content_bundles/content_choice.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/data/mod_profile/registry.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/ui/kit/tag_icon.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/library/uninstall.hpp"
#include "visible.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::library {

namespace {

namespace hacks = data::mod_profile::registry;

using Phase = QueueItem::Phase;

/// A whole percentage.
constexpr uint64_t percent_whole = 100;

/// Returns the language pack the game is showing its words from.
///
/// @param library the Library
/// @return the entry marked in use; null when the language is built in or not installed
const Entry* language_in_use(const Library& library) {
    for (const Entry& entry : library.entries)
        if (entry.id.kind == Kind::language && entry.installed != nullptr &&
            entry.installed->in_use)
            return &entry;
    return nullptr;
}

/// Returns an entry's badge: its listing's, else its installed copy's.
///
/// @param entry the entry
/// @return the badge, which points into the Library's inputs; null without one
const Badge* badge_of(const Entry& entry) {
    if (entry.listing != nullptr && entry.listing->badge)
        return &*entry.listing->badge;
    if (entry.installed != nullptr && entry.installed->badge)
        return &*entry.installed->badge;
    return nullptr;
}

/// Returns who made an entry, as the details name an author.
///
/// @param entry the entry
/// @return the author; empty when nobody is named
std::string author_of(const Entry& entry) {
    std::string author;
    if (entry.listing != nullptr)
        author = entry.listing->author.empty() ? entry.listing->publisher : entry.listing->author;
    if (author.empty() && entry.installed != nullptr)
        author = entry.installed->author;
    return author;
}

/// Returns an author with space and tab taken off either end.
///
/// @param author the author
/// @return the name inside that space
std::string_view trimmed_author(std::string_view author) noexcept {
    while (!author.empty() && (author.front() == ' ' || author.front() == '\t'))
        author.remove_prefix(1);
    while (!author.empty() && (author.back() == ' ' || author.back() == '\t'))
        author.remove_suffix(1);
    return author;
}

/// Tells whether an author is a name, ignoring ASCII case.
///
/// @param author the author, already trimmed
/// @param lower the name in lower case
/// @return true when they are the same letters
bool author_is(std::string_view author, std::string_view lower) noexcept {
    if (author.size() != lower.size())
        return false;
    for (std::size_t index = 0; index < author.size(); ++index) {
        unsigned char byte = static_cast<unsigned char>(author[index]);
        if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<unsigned char>(byte - 'A' + 'a');
        if (byte != static_cast<unsigned char>(lower[index]))
            return false;
    }
    return true;
}

/// Returns the author a mark is matched against.
///
/// The listing's author when that listing names one, otherwise the installed
/// manifest's. Empty when neither names one. The publisher is not read, so
/// a package that names no author shows no mark.
///
/// @param entry the entry
/// @return the author
std::string_view maker_author(const Entry& entry) noexcept {
    if (entry.listing != nullptr && !entry.listing->author.empty())
        return entry.listing->author;
    if (entry.installed != nullptr)
        return entry.installed->author;
    return {};
}

/// Returns a coverage as the Active tile states it.
///
/// @param text how texts are looked up
/// @param coverage the fraction, from 0 to 1
/// @return such as "Coverage 92%"
std::string coverage_line(const TextHooks& text, double coverage) {
    const double clamped = std::clamp(coverage, 0.0, 1.0);
    const auto percent = static_cast<uint64_t>(clamped * static_cast<double>(percent_whole) + 0.5);
    return filled(text, words::active_coverage, {{"percent", std::to_string(percent)}});
}

/// Finds a registry by its id.
///
/// @param inputs the inputs
/// @param id the registry's id
/// @return the registry, or null when the inputs do not name it
const Registry* find_registry(const Inputs& inputs, std::string_view id) {
    for (const Registry& registry : inputs.registries)
        if (registry.id == id)
            return &registry;
    return nullptr;
}

/// Tells whether a queue item is still to finish.
///
/// @param phase the item's phase
/// @return true from waiting to installing, and while held
bool pending(Phase phase) {
    return phase != Phase::failed && phase != Phase::installed;
}

/// Tells whether a queue item is being worked on now.
///
/// @param phase the item's phase
/// @return true while downloading, verifying, checking or installing
bool active(Phase phase) {
    return phase == Phase::downloading || phase == Phase::verifying || phase == Phase::checking ||
           phase == Phase::installing;
}

/// Lists the hacks a listing turns on that this Open Annihilation does not carry out.
///
/// @param listing the listing
/// @return the hack ids, in catalogue order
std::vector<std::string_view> missing_hacks(const Listing& listing) {
    std::vector<std::string_view> missing;
    for (const std::string& id : listing.hack_ids) {
        const hacks::Entry* entry = hacks::find_entry(id);
        if (entry == nullptr || !entry->implemented)
            missing.push_back(id);
    }
    return missing;
}

/// Names missing hacks: up to named_missing_hacks of them, then how many more.
///
/// @param missing the hack ids
/// @param text how texts are looked up
/// @return the list, such as "a.b, c.d, e.f · 2 more"
std::string
missing_hacks_text(const std::vector<std::string_view>& missing, const TextHooks& text) {
    std::string named;
    const std::size_t shown_count = std::min(missing.size(), named_missing_hacks);
    for (std::size_t index = 0; index < shown_count; ++index) {
        if (index != 0) {
            named += shown(text, words::list_separator);
            named.push_back(' ');
        }
        named += missing[index];
    }
    if (missing.size() <= named_missing_hacks)
        return named;
    const std::string more = std::to_string(missing.size() - named_missing_hacks);
    return filled(text, words::hacks_and_more, {{"hacks", named}, {"count", more}});
}

/// Writes why GET or UPDATE is off for an entry.
///
/// The reasons are tried in order: a game is being played; the registry's
/// downloads are off; for GET, the engine requirement, the base game and
/// the hacks; for UPDATE, what the update note says.
///
/// @param library the Library
/// @param entry the entry, with its state and registry fields set
/// @return the reason; empty when nothing blocks it
std::string blocked_reason(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    const Inputs& inputs = library.inputs;
    if (entry.state != State::get && entry.state != State::update)
        return {};
    if (inputs.in_match)
        return std::string(shown(text, words::blocked_in_match));
    const Registry* registry = find_registry(inputs, entry.id.registry);
    if (registry != nullptr && !registry->downloads_on) {
        if (!registry->downloads_off_reason.empty())
            return registry->downloads_off_reason;
        return filled(text, words::blocked_downloads_off, {{"registry", entry.registry_name}});
    }
    // A brain or a key layout that does not fit the game being played says so
    // on the row. That is information: it does not block GET or UPDATE.
    // An engine range a layout does not meet is the same.
    if (entry.id.kind == Kind::brain || entry.id.kind == Kind::key_layout)
        return {};
    if (entry.state == State::update) {
        const UpdateNote& update = *entry.update;
        switch (update.blocked) {
        case UpdateNote::Blocked::none:
            return {};
        case UpdateNote::Blocked::engine:
            return filled(text, words::blocked_engine, {{"range", update.blocked_detail}});
        case UpdateNote::Blocked::hacks:
            return filled(text, words::blocked_hacks, {{"hacks", update.blocked_detail}});
        case UpdateNote::Blocked::base:
            return filled(text, words::blocked_base, {{"base", update.blocked_detail}});
        }
        return {};
    }
    const Listing& listing = *entry.listing;
    if (const std::optional<formats::oamod::EngineRange> range =
            formats::oamod::parse_engine_range(listing.requires_engine)) {
        if (!formats::oamod::engine_range_met(*range, inputs.engine))
            return filled(text, words::blocked_engine, {{"range", engine_text(*range, text)}});
    }
    if (!listing.base.empty() && listing.base != inputs.base_game)
        return filled(text, words::blocked_base, {{"base", listing.base}});
    const std::vector<std::string_view> missing = missing_hacks(listing);
    if (!missing.empty())
        return filled(text, words::blocked_hacks, {{"hacks", missing_hacks_text(missing, text)}});
    return {};
}

/// Returns the first prerequisite no installed mutator satisfies.
///
/// A prerequisite is met by an installed mutator of the same id whose
/// version the range holds. An empty range is any version. The name is
/// returned when one is known, otherwise the id. An empty string means
/// every prerequisite is met.
///
/// @param inputs the Library's inputs
/// @param facts the mutator's facts
/// @return the first unmet prerequisite, or empty
std::string first_unmet_need(const Inputs& inputs, const MutatorFacts& facts) {
    for (const Prerequisite& need : facts.needs) {
        bool met = false;
        for (const Installed& item : inputs.installed) {
            if (item.kind != Kind::mutator || item.key != need.id)
                continue;
            formats::oamut::Condition condition;
            condition.id = need.id;
            condition.range_text = need.range;
            if (!need.range.empty()) {
                const std::optional<formats::oamut::VersionRange> range =
                    formats::oamut::parse_version_range(need.range);
                if (!range)
                    continue;
                condition.range = *range;
            }
            if (formats::oamut::condition_met(condition, need.id, item.version)) {
                met = true;
                break;
            }
        }
        if (!met)
            return need.name.empty() ? need.id : need.name;
    }
    return {};
}

/// Sets an entry's state, registry fields and whether it can act.
///
/// A mutator's compatibility and its first unmet prerequisite are recorded
/// on the entry. Neither blocks GET or UPDATE, and neither dims the row.
///
/// @param library the Library whose inputs the entry points into
/// @param[in,out] entry the entry, with its pointers set
void settle_entry(const Library& library, Entry& entry) {
    if (entry.update != nullptr)
        entry.state = State::update;
    else if (entry.installed != nullptr && entry.installed->playing)
        entry.state = State::playing;
    else if (entry.installed != nullptr)
        entry.state = State::installed;
    else
        entry.state = State::get;

    if (!entry.id.registry.empty()) {
        const Registry* registry = find_registry(library.inputs, entry.id.registry);
        entry.built_in = registry != nullptr && registry->built_in;
        entry.not_reviewed = !entry.built_in;
        entry.registry_name = registry != nullptr ? registry->name : entry.id.registry;
    }
    if (entry.id.kind == Kind::mutator) {
        if (const MutatorFacts* facts = mutator_facts(entry)) {
            entry.not_compatible = !works_with_played(library.inputs, *facts);
            if (facts->verdict && facts->verdict->state == Verdict::State::incompatible)
                entry.not_compatible = true;
            entry.needs_missing = first_unmet_need(library.inputs, *facts);
        }
    } else if (entry.id.kind == Kind::brain) {
        if (const BrainFacts* facts = brain_facts(entry)) {
            entry.not_compatible =
                !brain_unfit_reason(library.inputs, *facts, library.text).empty();
            if (facts->verdict && facts->verdict->state == Verdict::State::incompatible)
                entry.not_compatible = true;
        }
    } else if (entry.id.kind == Kind::key_layout) {
        // An unmet engine range, or a layout made for another mod, is
        // information. GET stays on, and the row is not dimmed.
        if (const KeyLayoutFacts* facts = key_facts(entry)) {
            if (const std::optional<formats::oamod::EngineRange> range =
                    formats::oamod::parse_engine_range(facts->requires_engine)) {
                if (!formats::oamod::engine_range_met(*range, library.inputs.engine))
                    entry.not_compatible = true;
            }
            if (!facts->works_with.empty() &&
                !layout_fits_played(library.inputs, facts->works_with))
                entry.not_compatible = true;
        }
    }
    entry.blocked = blocked_reason(library, entry);
    entry.can_act = entry.blocked.empty();
}

/// Tells whether a mod is played: an installed mod marked playing, or a
/// mod the inputs name outside the packages.
///
/// @param library the Library
/// @return true when one is
bool mod_is_played(const Library& library) {
    if (library.inputs.playing_mod)
        return true;
    for (const Installed& installed : library.inputs.installed)
        if (installed.kind == Kind::mod && installed.playing)
            return true;
    return false;
}

/// Sets the base game entry: played while no mod is, otherwise installed,
/// with its name, summary and badge, and with no package behind it.
///
/// @param library the Library
/// @param[in,out] entry the base game entry
void settle_base_game(const Library& library, Entry& entry) {
    entry.listing = nullptr;
    entry.installed = nullptr;
    entry.update = nullptr;
    entry.queued = nullptr;
    entry.replaces_registry_name.clear();
    entry.built_in = false;
    entry.not_reviewed = false;
    entry.registry_name.clear();
    entry.blocked.clear();
    entry.can_act = true;
    entry.state = mod_is_played(library) ? State::installed : State::playing;
    entry.badge = library.inputs.base_game_badge ? &*library.inputs.base_game_badge : nullptr;
    entry.shown_name = std::string(shown(library.text, words::no_mod));
    const ActiveContent face = active_content(library);
    entry.shown_summary =
        filled(library.text, words::active_as_made, {{"game", std::string(face.name)}});
}

/// Makes sure the base game entry is present, and settles it.
///
/// An entry a package already took under the same id is kept as the base
/// game entry: a package key cannot be base_game_key, and the entry offers
/// none of a package's actions.
///
/// @param[in,out] library the Library, its other entries already settled
void ensure_base_game(Library& library) {
    const EntryId id = base_game_id();
    std::optional<std::size_t> place;
    for (std::size_t index = 0; index < library.entries.size(); ++index)
        if (library.entries[index].id == id)
            place = index;
    if (!place) {
        Entry added;
        added.id = id;
        library.entries.push_back(std::move(added));
        place = library.entries.size() - 1;
    }
    settle_base_game(library, library.entries[*place]);
}

/// Tells whether a built-in language is the one the game shows.
///
/// A pack in use (`LanguageInUse::pack`) means none of them is. A tag names
/// one directly. With no tag, an empty name is English, and any other name
/// is that language's name in itself.
///
/// @param library the Library
/// @param tag the language's BCP-47 tag
/// @param endonym its name in itself
/// @return true when that language is in use
bool built_in_language_in_use(
    const Library& library, std::string_view tag, std::string_view endonym
) {
    const LanguageInUse& shown = library.inputs.language;
    if (!shown.pack.empty())
        return false;
    if (!shown.tag.empty())
        return shown.tag == tag;
    if (shown.name.empty())
        return tag == data::languages::english().tag;
    return shown.name == endonym;
}

/// Sets a built-in language entry: its name in itself and in English, in
/// use or not, and with no package behind it.
///
/// @param library the Library
/// @param language the language, one known_languages holds as built in
/// @param[in,out] entry the entry
void settle_built_in_language(
    const Library& library, const data::languages::Language& language, Entry& entry
) {
    entry.listing = nullptr;
    entry.installed = nullptr;
    entry.update = nullptr;
    entry.queued = nullptr;
    entry.replaces_registry_name.clear();
    entry.built_in = false;
    entry.not_reviewed = false;
    entry.registry_name.clear();
    entry.blocked.clear();
    entry.can_act = true;
    entry.badge = nullptr;
    entry.shown_name = std::string(language.endonym);
    entry.shown_summary = language.english_name == language.endonym
                              ? std::string{}
                              : std::string(language.english_name);
    entry.state = built_in_language_in_use(library, language.tag, language.endonym)
                      ? State::playing
                      : State::installed;
}

/// Makes sure each built-in, playable language has an entry, and settles it.
///
/// The list is the one Settings › Language shows above its packs:
/// known_languages, kept where the source is built in and the language is
/// playable. A package cannot take one of these ids.
///
/// @param[in,out] library the Library, its other entries already settled
void ensure_built_in_languages(Library& library) {
    const std::span<const data::languages::Language* const> languages =
        data::languages::known_languages();
    for (const data::languages::Language* language : languages) {
        if (language == nullptr || language->source != data::languages::Source::built_in ||
            !data::languages::playable(*language))
            continue;
        const EntryId id = built_in_language_id(language->tag);
        std::optional<std::size_t> place;
        for (std::size_t index = 0; index < library.entries.size(); ++index)
            if (library.entries[index].id == id)
                place = index;
        if (!place) {
            Entry added;
            added.id = id;
            library.entries.push_back(std::move(added));
            place = library.entries.size() - 1;
        }
        settle_built_in_language(library, *language, library.entries[*place]);
    }
}

/// Sets the built-in computer player: installed, with its name and summary,
/// and with no package behind it.
///
/// @param library the Library
/// @param[in,out] entry the built-in entry
void settle_built_in_brain(const Library& library, Entry& entry) {
    entry.listing = nullptr;
    entry.installed = nullptr;
    entry.update = nullptr;
    entry.queued = nullptr;
    entry.replaces_registry_name.clear();
    entry.built_in = false;
    entry.not_reviewed = false;
    entry.registry_name.clear();
    entry.blocked.clear();
    entry.can_act = true;
    entry.not_compatible = false;
    entry.needs_missing.clear();
    entry.is_default = false;
    entry.badge = nullptr;
    entry.shown_name = std::string(shown(library.text, words::built_in_brain_name));
    entry.shown_summary = std::string(shown(library.text, words::built_in_brain_summary));
    entry.state = State::installed;
}

/// Makes sure the built-in computer player is present, and settles it.
///
/// An entry a package already took under the same id is kept as the built-in
/// player: a package key cannot be built_in_brain_key, and the entry offers
/// none of a package's actions. The default is the installed brain whose key
/// is Inputs::default_brain, or this entry when that names none.
///
/// @param[in,out] library the Library, its other entries already settled
void ensure_built_in_brain(Library& library) {
    const EntryId id = built_in_brain_id();
    std::optional<std::size_t> place;
    for (std::size_t index = 0; index < library.entries.size(); ++index)
        if (library.entries[index].id == id)
            place = index;
    if (!place) {
        Entry added;
        added.id = id;
        library.entries.push_back(std::move(added));
        place = library.entries.size() - 1;
    }
    settle_built_in_brain(library, library.entries[*place]);
    const std::string& wanted = library.inputs.default_brain;
    bool named = false;
    for (Entry& entry : library.entries) {
        entry.is_default = false;
        if (wanted.empty() || entry.id.kind != Kind::brain || entry.installed == nullptr)
            continue;
        if (entry.id.key != wanted)
            continue;
        entry.is_default = true;
        named = true;
    }
    if (!named)
        library.entries[*place].is_default = true;
}

/// Sets OA default: installed, with its name and summary, and with no
/// package behind it.
///
/// @param library the Library
/// @param[in,out] entry the built-in entry
void settle_built_in_layout(const Library& library, Entry& entry) {
    entry.listing = nullptr;
    entry.installed = nullptr;
    entry.update = nullptr;
    entry.queued = nullptr;
    entry.replaces_registry_name.clear();
    entry.built_in = false;
    entry.not_reviewed = false;
    entry.registry_name.clear();
    entry.blocked.clear();
    entry.can_act = true;
    entry.not_compatible = false;
    entry.needs_missing.clear();
    entry.is_default = false;
    entry.badge = nullptr;
    entry.shown_name = std::string(shown(library.text, words::built_in_layout_name));
    entry.shown_summary = std::string(shown(library.text, words::built_in_layout_summary));
    entry.state = State::installed;
}

/// Makes sure OA default is present, and settles it.
///
/// An entry a package already took under the same id is kept as OA default:
/// a package key cannot be built_in_layout_key, and the entry offers none of
/// a package's actions.
///
/// @param[in,out] library the Library, its other entries already settled
void ensure_built_in_layout(Library& library) {
    const EntryId id = built_in_layout_id();
    std::optional<std::size_t> place;
    for (std::size_t index = 0; index < library.entries.size(); ++index)
        if (library.entries[index].id == id)
            place = index;
    if (!place) {
        Entry added;
        added.id = id;
        library.entries.push_back(std::move(added));
        place = library.entries.size() - 1;
    }
    settle_built_in_layout(library, library.entries[*place]);
}

/// Makes the selection one of the visible entries.
///
/// A selection that still shows stays. Otherwise the first visible entry
/// is selected, or nothing when none shows, and the details close.
///
/// @param[in,out] library the Library, its visible list up to date
void settle_selection(Library& library) {
    if (library.selected) {
        for (const std::size_t index : library.visible)
            if (library.entries[index].id == *library.selected)
                return;
    }
    if (library.visible.empty())
        library.selected.reset();
    else
        library.selected = library.entries[library.visible.front()].id;
    library.details_open = false;
}

/// Recomputes the visible entries and keeps the selection among them.
///
/// @param[in,out] library the Library
void recompute(Library& library) {
    update_visible(library);
    settle_selection(library);
    update_replays(library);
}

/// Writes a queue item's name and version.
///
/// @param item the item
/// @param text how texts are looked up
/// @return such as "Fixture Mod 4.9"; the name alone when it has no version
std::string package_text(const QueueItem& item, const TextHooks& text) {
    if (item.version.empty())
        return item.name;
    return filled(text, words::queue_package, {{"name", item.name}, {"version", item.version}});
}

/// Names a queue item's phase in one or a few words.
///
/// @param phase the phase
/// @param text how texts are looked up
/// @return the words, such as "checking"
std::string_view phase_text(Phase phase, const TextHooks& text) {
    switch (phase) {
    case Phase::waiting:
        return shown(text, words::phase_waiting);
    case Phase::downloading:
        return shown(text, words::phase_downloading);
    case Phase::verifying:
        return shown(text, words::phase_verifying);
    case Phase::checking:
        return shown(text, words::phase_checking);
    case Phase::installing:
        return shown(text, words::phase_installing);
    case Phase::held:
        return shown(text, words::phase_held);
    case Phase::failed:
        return shown(text, words::phase_failed);
    case Phase::installed:
        return shown(text, words::phase_installed);
    }
    return {};
}

/// Picks the queue item the footer's first line describes.
///
/// @param queue the queue
/// @return its index; the queue is not empty
std::size_t headline_item(const std::vector<QueueItem>& queue) {
    const auto first_where = [&](auto&& wanted) -> std::optional<std::size_t> {
        for (std::size_t index = 0; index < queue.size(); ++index)
            if (wanted(queue[index].phase))
                return index;
        return std::nullopt;
    };
    if (const auto index = first_where([](Phase phase) { return phase == Phase::downloading; }))
        return *index;
    if (const auto index = first_where(active))
        return *index;
    if (const auto index = first_where([](Phase phase) { return phase == Phase::failed; }))
        return *index;
    if (const auto index = first_where([](Phase phase) { return phase == Phase::held; }))
        return *index;
    if (const auto index = first_where([](Phase phase) { return phase == Phase::waiting; }))
        return *index;
    return queue.size() - 1;
}

/// Writes the footer's first line for a queue item.
///
/// @param item the item
/// @param text how texts are looked up
/// @return the line
std::string first_queue_line(const QueueItem& item, const TextHooks& text) {
    switch (item.phase) {
    case Phase::waiting:
        return filled(text, words::queue_waiting, {{"package", package_text(item, text)}});
    case Phase::downloading:
        if (item.total_bytes == 0)
            return filled(
                text, words::queue_downloading_unsized, {{"package", package_text(item, text)}}
            );
        return filled(
            text,
            words::queue_downloading,
            {{"package", package_text(item, text)},
             {"progress", progress_text(item.done_bytes, item.total_bytes, text)}}
        );
    case Phase::verifying:
        return filled(text, words::queue_verifying, {{"name", item.name}});
    case Phase::checking:
        return filled(text, words::queue_checking, {{"name", item.name}});
    case Phase::installing:
        return filled(text, words::queue_installing, {{"name", item.name}});
    case Phase::held:
        return filled(text, words::queue_held, {{"name", item.name}});
    case Phase::failed:
        if (item.retryable)
            return filled(text, words::queue_failed_retry, {{"problem", item.problem}});
        return item.problem;
    case Phase::installed:
        switch (item.update_rules) {
        case UpdateNote::Rules::same:
            break;
        case UpdateNote::Rules::changes:
            return filled(
                text,
                words::queue_updated_changes,
                {{"name", item.name}, {"new", item.update_to}, {"old", item.update_from}}
            );
        case UpdateNote::Rules::unknown:
            return filled(
                text,
                words::queue_updated_unknown,
                {{"name", item.name}, {"new", item.update_to}, {"old", item.update_from}}
            );
        }
        return filled(text, words::queue_installed, {{"name", item.name}});
    }
    return {};
}

/// Writes the footer's line for a small screen.
///
/// @param item the item the first line describes
/// @param text how texts are looked up
/// @return the line
std::string compact_queue_line(const QueueItem& item, const TextHooks& text) {
    if (item.phase == Phase::downloading) {
        uint64_t percent = 0;
        if (item.total_bytes != 0 && item.done_bytes >= item.total_bytes)
            percent = percent_whole;
        else if (
            item.total_bytes != 0 &&
            item.done_bytes <= std::numeric_limits<uint64_t>::max() / percent_whole
        )
            percent = item.done_bytes * percent_whole / item.total_bytes;
        else if (item.total_bytes != 0)
            percent = item.done_bytes / (item.total_bytes / percent_whole);
        const std::string number = std::to_string(percent);
        return filled(text, words::queue_percent, {{"name", item.name}, {"percent", number}});
    }
    if (item.phase == Phase::installed && item.update_rules != UpdateNote::Rules::same)
        return filled(text, words::queue_rules_changed, {{"name", item.name}});
    return filled(
        text, words::queue_phase, {{"name", item.name}, {"phase", phase_text(item.phase, text)}}
    );
}

/// Writes the line under an entry's name while its queue item is unfinished.
///
/// @param item the item
/// @param text how texts are looked up
/// @return the line
std::string queue_status(const QueueItem& item, const TextHooks& text) {
    switch (item.phase) {
    case Phase::waiting:
        return std::string(shown(text, words::status_waiting));
    case Phase::downloading:
        if (item.total_bytes == 0)
            return std::string(shown(text, words::status_downloading_unsized));
        return filled(
            text,
            words::status_downloading,
            {{"progress", progress_text(item.done_bytes, item.total_bytes, text)}}
        );
    case Phase::verifying:
        return std::string(shown(text, words::status_verifying));
    case Phase::checking:
        return std::string(shown(text, words::status_checking));
    case Phase::installing:
        return std::string(shown(text, words::status_installing));
    case Phase::held:
        return filled(text, words::queue_held, {{"name", item.name}});
    case Phase::failed:
        if (item.problem.empty())
            return std::string(shown(text, words::status_failed));
        return item.problem;
    case Phase::installed:
        break;
    }
    return {};
}

/// Writes the Rules fact of an update.
///
/// @param library the Library
/// @param entry the entry, with an update
/// @return the fact
Fact update_rules_fact(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    const UpdateNote& update = *entry.update;
    const ChangeTexts names = change_texts(*entry.installed, update, text);
    const std::string from = update.from_rules ? rules_text(*update.from_rules) : std::string();
    const std::string to = update.to_rules ? rules_text(*update.to_rules) : std::string();
    Fact fact;
    fact.long_label = shown(text, words::fact_rules);
    fact.short_label = fact.long_label;
    switch (update.rules) {
    case UpdateNote::Rules::same:
        fact.long_value = from.empty() || to.empty()
                              ? std::string(shown(text, words::rules_same_short))
                              : filled(text, words::rules_same, {{"from", from}, {"to", to}});
        fact.short_value = shown(text, words::rules_same_short);
        break;
    case UpdateNote::Rules::changes:
        fact.long_value = filled(
            text,
            words::rules_changes,
            {{"from", from}, {"to", to}, {"old", names.from}, {"new", names.to}}
        );
        fact.short_value = filled(text, words::rules_changes_short, {{"old", names.from_short}});
        fact.mark = Mark::warn;
        break;
    case UpdateNote::Rules::unknown:
        fact.long_value =
            filled(text, words::rules_unknown, {{"old", names.from}, {"new", names.to}});
        fact.short_value = shown(text, words::rules_unknown_short);
        fact.mark = Mark::warn;
        break;
    }
    return fact;
}

/// Makes a fact whose long and short forms share a label.
///
/// @param label the label, looked up
/// @param long_value the long value
/// @param short_value the short value
/// @param mark how the value is marked
/// @return the fact
Fact fact_of(std::string_view label, std::string long_value, std::string short_value, Mark mark) {
    Fact fact;
    fact.long_label = label;
    fact.short_label = label;
    fact.long_value = std::move(long_value);
    fact.short_value = std::move(short_value);
    fact.mark = mark;
    return fact;
}

/// Joins phrases with a comma between all but the last pair.
///
/// @param text how texts are looked up
/// @param parts the phrases
/// @param last the pattern for the last pair
/// @return the joined phrases; empty when there are none
std::string
join_parts(const TextHooks& text, const std::vector<std::string>& parts, std::string_view last) {
    if (parts.empty())
        return {};
    if (parts.size() == 1)
        return parts.front();
    std::string joined = parts.front();
    for (std::size_t index = 1; index + 1 < parts.size(); ++index)
        joined = filled(text, words::names_comma, {{"left", joined}, {"right", parts[index]}});
    return filled(text, last, {{"left", joined}, {"right", parts.back()}});
}

/// Tells whether an installed mutator meets one prerequisite.
///
/// @param inputs the Library's inputs
/// @param need the prerequisite
/// @return true when an installed copy of that id is inside the range
bool prerequisite_met(const Inputs& inputs, const Prerequisite& need) {
    for (const Installed& item : inputs.installed) {
        if (item.kind != Kind::mutator || item.key != need.id)
            continue;
        formats::oamut::Condition condition;
        condition.id = need.id;
        condition.range_text = need.range;
        if (!need.range.empty()) {
            const std::optional<formats::oamut::VersionRange> range =
                formats::oamut::parse_version_range(need.range);
            if (!range)
                continue;
            condition.range = *range;
        }
        if (formats::oamut::condition_met(condition, need.id, item.version))
            return true;
    }
    return false;
}

/// The name a Checked fact fills for the mod being played.
///
/// @param inputs the Library's inputs
/// @param text how texts are looked up
/// @return the played mod's name, else the playing mod's, else "No Mod"
std::string played_mod_name(const Inputs& inputs, const TextHooks& text) {
    if (!inputs.played.name.empty())
        return inputs.played.name;
    if (inputs.playing_mod && !inputs.playing_mod->name.empty())
        return inputs.playing_mod->name;
    return std::string(shown(text, words::no_mod));
}

/// Writes a mutator's version for its "not installed" status.
///
/// A revision above 0 is included, including 1, as "2.0 · rev 1". A revision
/// of 0 is the version alone.
///
/// @param version the version, as written
/// @param revision the packaging revision
/// @param text how texts are looked up
/// @return the version
std::string
mutator_status_version(std::string_view version, int64_t revision, const TextHooks& text) {
    if (revision <= 0)
        return std::string(version);
    const std::string number = std::to_string(revision);
    return filled(text, words::version_with_revision, {{"version", version}, {"revision", number}});
}

/// Appends a mutator's facts after Author: Works with, Checked, Needs,
/// Options, Changes and Rules. From is written by the caller.
///
/// @param library the Library
/// @param entry the mutator
/// @param[in,out] list the facts so far
void append_mutator_facts(const Library& library, const Entry& entry, std::vector<Fact>& list) {
    const TextHooks& text = library.text;
    const Listing* listing = entry.listing;
    const MutatorFacts* mutator = mutator_facts(entry);
    const MutatorFacts empty;
    const MutatorFacts& facts = mutator != nullptr ? *mutator : empty;

    std::vector<std::string> mod_names;
    bool any_mod = facts.works_with.empty();
    for (const WorksWith& item : facts.works_with) {
        if (item.id == "*")
            any_mod = true;
        else if (!item.name.empty())
            mod_names.push_back(item.name);
        else if (!item.id.empty())
            mod_names.push_back(item.id);
    }
    const std::string works = any_mod ? std::string(shown(text, words::works_with_any))
                                      : join_parts(text, mod_names, words::names_and);
    if (!works.empty()) {
        list.push_back(fact_of(
            shown(text, words::fact_works_with),
            works,
            works,
            entry.not_compatible ? Mark::warn : Mark::none
        ));
    }

    if (entry.installed != nullptr && facts.verdict) {
        const CheckedWords checked =
            checked_text(*facts.verdict, played_mod_name(library.inputs, text), text);
        list.push_back(
            fact_of(shown(text, words::fact_checked), checked.value, checked.value, checked.mark)
        );
    }

    for (const Prerequisite& need : facts.needs) {
        const std::string name = need.name.empty() ? need.id : need.name;
        if (name.empty())
            continue;
        const std::string range = range_words(need.range, text);
        const bool met = prerequisite_met(library.inputs, need);
        // An empty range would leave a blank in "{name} {range}". The met
        // line reuses the row's "{name} ✓".
        const std::string value =
            range.empty() ? filled(
                                text,
                                met ? words::name_met : words::needs_mutator_missing_name,
                                {{"name", name}}
                            )
                          : filled(
                                text,
                                met ? words::needs_mutator_met : words::needs_mutator_missing,
                                {{"name", name}, {"range", range}}
                            );
        list.push_back(
            fact_of(shown(text, words::fact_needs), value, value, met ? Mark::good : Mark::warn)
        );
    }
    if (listing != nullptr) {
        if (const std::optional<formats::oamod::EngineRange> range =
                formats::oamod::parse_engine_range(listing->requires_engine)) {
            const bool met = formats::oamod::engine_range_met(*range, library.inputs.engine);
            list.push_back(fact_of(
                shown(text, words::fact_needs),
                filled(text, words::needs_engine, {{"range", engine_text(*range, text)}}),
                filled(
                    text, words::needs_engine_short, {{"range", engine_short_text(*range, text)}}
                ),
                met ? Mark::good : Mark::warn
            ));
        }
    }

    for (const OptionLine& option : facts.options) {
        if (option.label.empty() && option.values.empty())
            continue;
        const std::string values = join_parts(text, option.values, words::names_or);
        const std::string value =
            filled(text, words::option_values, {{"label", option.label}, {"values", values}});
        list.push_back(fact_of(shown(text, words::fact_options), value, value, Mark::none));
    }

    std::vector<std::string> layers;
    for (const std::string& id : facts.layers) {
        const std::string_view word = layer_word(id);
        if (!word.empty())
            layers.push_back(std::string(shown(text, word)));
        else if (!id.empty())
            layers.push_back(id);
    }
    if (!layers.empty()) {
        const std::string changes = join_parts(text, layers, words::names_and);
        list.push_back(fact_of(shown(text, words::fact_changes), changes, changes, Mark::none));
    }

    const std::string rules(shown(text, words::rules_mutator));
    list.push_back(fact_of(shown(text, words::fact_rules), rules, rules, Mark::none));
}

/// Returns the name an expansion shows. An unknown id is shown as itself.
///
/// @param text how texts are looked up
/// @param id the expansion's id
/// @return the name
std::string expansion_name(const TextHooks& text, std::string_view id) {
    const oa::data::content_bundles::Bundle* bundle = oa::data::content_bundles::find_bundle(id);
    if (bundle == nullptr)
        return std::string(id);
    return std::string(shown(text, bundle->english_name));
}

/// Tells whether an expansion is on in the pending content.
///
/// @param inputs the Library's inputs
/// @param id the expansion's id
/// @return true when it is on
bool expansion_on(const Inputs& inputs, std::string_view id) {
    return std::find(inputs.content.enabled.begin(), inputs.content.enabled.end(), id) !=
           inputs.content.enabled.end();
}

/// Appends a brain's facts after Author: Levels, Works with, Needs, Full
/// awareness, Network and Checked. Size and From are written by the caller.
///
/// @param library the Library
/// @param entry the brain
/// @param[in,out] list the facts so far
void append_brain_facts(const Library& library, const Entry& entry, std::vector<Fact>& list) {
    const TextHooks& text = library.text;
    const BrainFacts* brain = brain_facts(entry);
    const BrainFacts empty;
    const BrainFacts& facts = brain != nullptr ? *brain : empty;

    std::vector<std::string> level_names;
    for (const BrainLevel& level : facts.levels) {
        if (!level.name.empty())
            level_names.push_back(level.name);
    }
    if (!level_names.empty()) {
        const std::string levels = join_names(text, level_names);
        list.push_back(fact_of(shown(text, words::fact_levels), levels, levels, Mark::none));
    }

    const BrainWorksWith works = brain_works_with(library.inputs, facts, text);
    const std::string works_text =
        works.any ? std::string(shown(text, words::works_with_any)) : join_or(text, works.names);
    if (!works_text.empty()) {
        list.push_back(fact_of(
            shown(text, words::fact_works_with),
            works_text,
            works_text,
            works.fits ? Mark::none : Mark::warn
        ));
    }

    if (const std::optional<formats::oamod::EngineRange> range =
            formats::oamod::parse_engine_range(facts.requires_engine)) {
        const bool met = formats::oamod::engine_range_met(*range, library.inputs.engine);
        list.push_back(fact_of(
            shown(text, words::fact_needs),
            filled(text, words::needs_engine, {{"range", engine_text(*range, text)}}),
            filled(text, words::needs_engine_short, {{"range", engine_short_text(*range, text)}}),
            met ? Mark::good : Mark::warn
        ));
    }
    for (const std::string& expansion : facts.requires_expansions) {
        if (expansion.empty())
            continue;
        const std::string name = expansion_name(text, expansion);
        const bool on = expansion_on(library.inputs, expansion);
        list.push_back(
            fact_of(shown(text, words::fact_needs), name, name, on ? Mark::good : Mark::warn)
        );
    }

    if (facts.full_awareness) {
        const std::string sees(shown(text, words::full_awareness_sees));
        list.push_back(fact_of(shown(text, words::chip_full_awareness), sees, sees, Mark::warn));
    }
    if (facts.network_bytes > 0) {
        const std::string value =
            filled(text, words::network_learned, {{"size", size_text(facts.network_bytes, text)}});
        list.push_back(fact_of(shown(text, words::fact_network), value, value, Mark::none));
    }

    if (entry.installed != nullptr && facts.verdict) {
        const CheckedWords checked =
            checked_text(*facts.verdict, played_mod_name(library.inputs, text), text);
        list.push_back(
            fact_of(shown(text, words::fact_checked), checked.value, checked.value, checked.mark)
        );
    }
}

/// Returns a key as a fact names it: its keycaps joined with "+", then its
/// gesture word.
///
/// @param chord the key
/// @return the text; empty for no key
std::string chord_words(const KeyChord& chord) {
    std::string text;
    for (const std::string& cap : chord.keys) {
        if (!text.empty())
            text.push_back('+');
        text += cap;
    }
    if (!chord.gesture.empty() && !text.empty()) {
        text.push_back(' ');
        text += chord.gesture;
    }
    return text;
}

/// The most own changes the Your changes fact names before "and {count} more".
constexpr std::size_t own_changes_named = 3;

/// Returns the Your changes fact's value: up to three changes by command and
/// key ("Patrol on Q, Cloak on K and 2 more"), or their count when the host
/// names none.
///
/// @param facts the layout's facts
/// @param text how texts are looked up
/// @return the value; empty when the layout holds none of the player's changes
std::string your_changes_text(const KeyLayoutFacts& facts, const TextHooks& text) {
    if (facts.own_list.empty()) {
        if (facts.own_changes == 0)
            return {};
        if (facts.own_changes == 1)
            return std::string(shown(text, words::own_count_one));
        return filled(text, words::own_count_many, {{"count", std::to_string(facts.own_changes)}});
    }
    std::vector<std::string> parts;
    const std::size_t named = std::min(facts.own_list.size(), own_changes_named);
    for (std::size_t index = 0; index < named; ++index) {
        const KeyMove& change = facts.own_list[index];
        const std::string command(shown(text, change.command));
        const std::string key = chord_words(change.after);
        parts.push_back(
            key.empty() ? filled(text, words::own_change_off, {{"command", command}})
                        : filled(text, words::own_change_on, {{"command", command}, {"key", key}})
        );
    }
    const std::size_t total =
        std::max(static_cast<std::size_t>(facts.own_changes), facts.own_list.size());
    if (total <= named)
        return join_parts(text, parts, words::names_and);
    // Every change named is joined with a comma, and the count of the rest
    // follows: "Patrol on Q, Cloak on K and 3 more".
    std::string joined = parts.front();
    for (std::size_t index = 1; index < parts.size(); ++index)
        joined = filled(text, words::names_comma, {{"left", joined}, {"right", parts[index]}});
    return joined + " " +
           filled(text, words::names_more, {{"count", std::to_string(total - named)}});
}

/// Returns the keyboards a layout works with, as Works with names them.
///
/// @param keyboard the layout's keyboard: "ansi", "iso", "jis", "any" or empty
/// @param text how texts are looked up
/// @return the words; "any keyboard" when it names none
std::string works_keyboard(std::string_view keyboard, const TextHooks& text) {
    if (keyboard == "ansi")
        return std::string(shown(text, words::works_keyboard_ansi));
    if (keyboard == "iso")
        return std::string(shown(text, words::works_keyboard_iso));
    if (keyboard == "jis")
        return std::string(shown(text, words::works_keyboard_jis));
    return std::string(shown(text, words::works_keyboard_any));
}

/// Appends a key layout's facts, said by what it does: Changes, Your
/// changes, Asks for, Works with (its mods, keyboards and interface), Needs
/// and Not in this version. The version, the author, the size and where it
/// is from are written by the caller, after these. An unmet engine range is
/// a warning. It does not block GET.
///
/// @param library the Library
/// @param entry the layout
/// @param[in,out] list the facts so far
void append_key_facts(const Library& library, const Entry& entry, std::vector<Fact>& list) {
    const TextHooks& text = library.text;
    const KeyLayoutFacts* keys = key_facts(entry);
    const KeyLayoutFacts empty;
    const KeyLayoutFacts& facts = keys != nullptr ? *keys : empty;
    const bool built_in = is_built_in_layout(entry.id);

    if (facts.changes > 0) {
        const std::string value =
            facts.changes == 1
                ? std::string(shown(text, words::commands_one))
                : filled(text, words::commands_many, {{"count", std::to_string(facts.changes)}});
        list.push_back(fact_of(shown(text, words::fact_changes), value, value, Mark::none));
    }

    if (const std::string yours = your_changes_text(facts, text); !yours.empty())
        list.push_back(fact_of(shown(text, words::fact_your_changes), yours, yours, Mark::none));

    if (!facts.helpers.empty()) {
        std::vector<std::string> labels;
        for (const std::string& token : facts.helpers) {
            const std::string label = key_helper_label(token, text);
            if (!label.empty())
                labels.push_back(label);
        }
        if (!labels.empty()) {
            const std::string asks = join_parts(text, labels, words::names_and);
            list.push_back(fact_of(shown(text, words::fact_asks_for), asks, asks, Mark::none));
        }
    }

    std::string works_text(shown(text, words::works_with_any));
    Mark works_mark = Mark::none;
    if (!built_in && !facts.works_with.empty()) {
        BrainFacts stand_in;
        stand_in.works_with = facts.works_with;
        const BrainWorksWith works = brain_works_with(library.inputs, stand_in, text);
        if (!works.any)
            works_text = join_or(text, works.names);
        works_mark = works.fits ? Mark::none : Mark::warn;
    }
    const auto joined = [&](std::string left, std::string_view right) {
        if (left.empty())
            return std::string(right);
        return filled(text, words::fact_join, {{"left", left}, {"right", std::string(right)}});
    };
    works_text =
        joined(std::move(works_text), works_keyboard(built_in ? "" : facts.keyboard, text));
    if (!built_in && facts.pointer == "left-click")
        works_text = joined(std::move(works_text), shown(text, words::works_pointer_left));
    else if (!built_in && facts.pointer == "right-click")
        works_text = joined(std::move(works_text), shown(text, words::works_pointer_right));
    list.push_back(
        fact_of(shown(text, words::fact_works_with), works_text, works_text, works_mark)
    );

    if (!built_in) {
        if (const std::optional<formats::oamod::EngineRange> range =
                formats::oamod::parse_engine_range(facts.requires_engine)) {
            const bool met = formats::oamod::engine_range_met(*range, library.inputs.engine);
            list.push_back(fact_of(
                shown(text, words::fact_needs),
                filled(text, words::needs_engine, {{"range", engine_text(*range, text)}}),
                filled(
                    text, words::needs_engine_short, {{"range", engine_short_text(*range, text)}}
                ),
                met ? Mark::good : Mark::warn
            ));
        }
    }

    if (facts.unknown_actions > 0) {
        const std::string value = facts.unknown_actions == 1
                                      ? std::string(shown(text, words::not_in_version_one))
                                      : filled(
                                            text,
                                            words::not_in_version_many,
                                            {{"count", std::to_string(facts.unknown_actions)}}
                                        );
        list.push_back(fact_of(shown(text, words::fact_not_in_version), value, value, Mark::warn));
    }
}

/// Appends one "Key layouts" fact for each layout whose works-with names
/// this mod. The value is the layout's name, and it opens Keys with that
/// layout selected.
///
/// @param library the Library
/// @param entry the mod
/// @param[in,out] list the facts so far
void append_mod_key_layouts(const Library& library, const Entry& entry, std::vector<Fact>& list) {
    if (entry.id.kind != Kind::mod || is_base_game(entry.id))
        return;
    const TextHooks& text = library.text;
    for (const Entry& other : library.entries) {
        if (other.id.kind != Kind::key_layout || is_built_in_layout(other.id))
            continue;
        const KeyLayoutFacts* facts = key_facts(other);
        if (facts == nullptr)
            continue;
        bool names = false;
        for (const WorksWith& item : facts->works_with) {
            if (item.id == entry.id.key) {
                names = true;
                break;
            }
        }
        if (!names)
            continue;
        Fact fact = fact_of(
            shown(text, words::fact_key_layouts),
            std::string(entry_name(other)),
            std::string(entry_name(other)),
            Mark::none
        );
        fact.opens = other.id;
        list.push_back(std::move(fact));
    }
}

/// Tells whether a finished queue item still stands in for the installed copy.
///
/// The install can finish before the installed packages are read again, and
/// the note from the last search stays. While that reading is still the one
/// the item finished against, the item's release is the copy in place. A
/// later reading is the copy on disk: a roll back, or an older item, no
/// longer hides the note. When the inputs name no reading, or the item names
/// none, the finished release hides the note on its own.
///
/// @param library the Library, with its inputs stored
/// @param item the queue item
/// @return true when this finished item still counts as the copy in place
bool finished_item_stands_in(const Library& library, const QueueItem& item) {
    if (item.phase != Phase::installed || item.release <= 0)
        return false;
    if (library.inputs.installed_generation == 0 || item.finished_scan == 0)
        return true;
    return item.finished_scan == library.inputs.installed_generation;
}

/// Tells whether an update is already in place.
///
/// The installed release, or a finished queue item that still stands in for
/// it, both above 0 and at least the note's, means the player already has
/// that catalogue release. A release of 0 names none, and a held item is not
/// finished. The listing's release is the newest the catalogue names, not
/// the copy in place.
///
/// @param library the Library, with its inputs stored
/// @param update the note
/// @return true when that release is already installed or queued as installed
bool update_already_in_place(const Library& library, const UpdateNote& update) {
    for (const Installed& installed : library.inputs.installed) {
        if (installed.registry == update.registry && installed.kind == update.kind &&
            installed.key == update.key && installed.release > 0 &&
            installed.release >= update.to_release)
            return true;
    }
    for (const QueueItem& item : library.inputs.queue) {
        if (item.registry == update.registry && item.kind == update.kind &&
            item.key == update.key && finished_item_stands_in(library, item) &&
            item.release >= update.to_release)
            return true;
    }
    return false;
}

} // namespace

namespace {

/// The name a player reads for an action id.
///
/// The catalogue's short name wins. Otherwise the id's last segment is
/// shown, without a trailing "-modifier", and with its first letter capital.
///
/// @param id the action id
/// @return the name
std::string action_face(std::string_view id) {
    if (const oa::data::input_actions::Action* action = oa::data::input_actions::find(id)) {
        if (!action->words.name.empty())
            return std::string(action->words.name);
    }
    const std::size_t dot = id.rfind('.');
    std::string_view tail = dot == std::string_view::npos ? id : id.substr(dot + 1);
    constexpr std::string_view suffix = "-modifier";
    if (tail.size() > suffix.size() && tail.substr(tail.size() - suffix.size()) == suffix)
        tail.remove_suffix(suffix.size());
    std::string face(tail);
    if (!face.empty() && face.front() >= 'a' && face.front() <= 'z')
        face.front() = static_cast<char>(face.front() - 'a' + 'A');
    return face;
}

} // namespace

bool layout_fits_played(const Inputs& inputs, const std::vector<WorksWith>& works) {
    if (works.empty())
        return true;
    for (const WorksWith& item : works) {
        if (item.id == "*")
            return true;
        if (item.id == inputs.base_game) {
            if (inputs.played.id.empty())
                return true;
            continue;
        }
        formats::oamut::Condition condition;
        condition.id = item.id;
        condition.range_text = item.range;
        if (!item.range.empty()) {
            const std::optional<formats::oamut::VersionRange> range =
                formats::oamut::parse_version_range(item.range);
            if (!range)
                continue;
            condition.range = *range;
        }
        if (formats::oamut::condition_met(condition, inputs.played.id, inputs.played.version))
            return true;
    }
    return false;
}

bool layout_made_for_played(const Inputs& inputs, const std::vector<WorksWith>& works) {
    if (inputs.played.id.empty())
        return false;
    for (const WorksWith& item : works) {
        if (item.id != inputs.played.id)
            continue;
        formats::oamut::Condition condition;
        condition.id = item.id;
        condition.range_text = item.range;
        if (!item.range.empty()) {
            const std::optional<formats::oamut::VersionRange> range =
                formats::oamut::parse_version_range(item.range);
            if (!range)
                continue;
            condition.range = *range;
        }
        if (formats::oamut::condition_met(condition, inputs.played.id, inputs.played.version))
            return true;
    }
    return false;
}

std::string key_helper_name(std::string_view token) {
    const std::size_t colon = token.find(':');
    const std::string_view head = token.substr(0, colon);
    if (head == "toggle" && colon != std::string_view::npos)
        return "toggle." + std::string(token.substr(colon + 1));
    if (head == "hold-to-confirm" && colon != std::string_view::npos)
        return "hold-to-confirm." + std::string(token.substr(colon + 1));
    return std::string(head);
}

std::string key_helper_label(std::string_view token, const TextHooks& text) {
    const std::size_t colon = token.find(':');
    const std::string_view head = token.substr(0, colon);
    const std::string_view rest =
        colon == std::string_view::npos ? std::string_view{} : token.substr(colon + 1);
    if (head == "toggle")
        return filled(text, words::use_latch, {{"action", action_face(rest)}});
    if (head == "hold-to-confirm") {
        if (rest.empty())
            return std::string(shown(text, words::use_hold_plain));
        return filled(text, words::use_hold, {{"action", action_face(rest)}});
    }
    if (head == "sticky-modifiers")
        return std::string(shown(text, words::use_sticky));
    if (head == "pointer-keys")
        return std::string(shown(text, words::use_pointer_keys));
    if (head == "edge-scroll")
        return std::string(shown(text, words::use_edge_off));
    if (head == "radial-orders") {
        if (rest == "hold-middle")
            return std::string(shown(text, words::use_wheel_middle));
        return std::string(shown(text, words::use_wheel_right));
    }
    return std::string(token);
}

bool layout_in_use(const Library& library, const Entry& entry) {
    if (entry.id.kind != Kind::key_layout)
        return false;
    const std::string& per_mod = library.inputs.keys_for_mod;
    const std::string& global = library.inputs.keys_layout;
    if (per_mod.empty() && global.empty()) {
        if (const KeyLayoutFacts* facts = key_facts(entry); facts != nullptr && facts->in_use)
            return true;
        for (const Entry& other : library.entries) {
            if (const KeyLayoutFacts* facts = key_facts(other); facts != nullptr && facts->in_use)
                return false;
        }
        return is_built_in_layout(entry.id);
    }
    const std::string_view wanted =
        !per_mod.empty() ? std::string_view(per_mod) : std::string_view(global);
    if (layout_names_oa_default(wanted))
        return is_built_in_layout(entry.id);
    if (is_built_in_layout(entry.id)) {
        for (const Entry& other : library.entries) {
            if (other.id.kind == Kind::key_layout && other.installed != nullptr &&
                other.id.key == wanted)
                return false;
        }
        return true;
    }
    return entry.installed != nullptr && entry.id.key == wanted;
}

std::string layout_in_effect(const Inputs& inputs) {
    const std::string& wanted =
        !inputs.keys_for_mod.empty() ? inputs.keys_for_mod : inputs.keys_layout;
    if (layout_names_oa_default(wanted))
        return "oa-default";
    return wanted;
}

std::string own_changes_line(uint32_t count, const TextHooks& text) {
    if (count == 0)
        return {};
    if (count == 1)
        return std::string(shown(text, words::own_changes_one));
    return filled(text, words::own_changes_many, {{"count", std::to_string(count)}});
}

std::string layout_made_for_line(const Library& library, const Entry& entry) {
    const KeyLayoutFacts* facts = key_facts(entry);
    if (facts == nullptr)
        return {};
    if (!facts->made_for.empty())
        return facts->made_for;
    if (!layout_made_for_played(library.inputs, facts->works_with))
        return {};
    const std::string name =
        library.inputs.played.name.empty() ? library.inputs.played.id : library.inputs.played.name;
    if (name.empty())
        return {};
    return filled(library.text, words::made_for, {{"names", name}});
}

std::string queue_status_text(const QueueItem& item, const TextHooks& text) {
    return queue_status(item, text);
}

PackageMaker package_maker(std::string_view author) noexcept {
    author = trimmed_author(author);
    if (author_is(author, "openannihilation") || author_is(author, "open annihilation") ||
        author_is(author, "oa team"))
        return PackageMaker::open_annihilation;
    // Keep the previous author spelling for compatibility with installed
    // manifests and registry descriptors that still name the developer.
    if (author_is(author, words::developer) || author_is(author, "cavedog entertainment"))
        return PackageMaker::developer;
    return PackageMaker::none;
}

PackageMaker entry_maker(const Entry& entry) noexcept {
    if (!entry.built_in)
        return PackageMaker::none;
    return package_maker(maker_author(entry));
}

namespace {

/// Uses one explicit size across the two copies of a map. For a map
/// without terrain metadata the package size is the fallback. Only accept
/// the author's dimensions when both sides differ by exactly one.
///
/// @param[in,out] map the listed map, or a map found only on disk
/// @param summary the pack summary for a single map
/// @param installed the matching installed map, if any
void reconcile_map_size(MapLine& map, std::string_view summary, const MapLine* installed) {
    if (installed != nullptr && !installed->size.empty())
        map.size = installed->size;
    std::string named_size;
    for (const std::string_view description :
         {summary,
          std::string_view(map.description),
          installed != nullptr ? std::string_view(installed->description) : std::string_view{}}) {
        constexpr std::string_view digits = "0123456789";
        constexpr std::string_view spaces = " \t";
        constexpr std::string_view boundaries = " \t\r\n()[]{}:-,.;!?";
        for (std::size_t cross = description.find_first_of("xX"); cross != std::string_view::npos;
             cross = description.find_first_of("xX", cross + 1)) {
            if (cross == 0)
                continue;
            const auto left = description.find_last_not_of(spaces, cross - 1);
            const auto right = description.find_first_not_of(spaces, cross + 1);
            if (left == std::string_view::npos || right == std::string_view::npos)
                continue;
            const auto before = description.find_last_not_of(digits, left);
            const auto after = description.find_first_not_of(digits, right);
            if ((before != std::string_view::npos &&
                 boundaries.find(description[before]) == std::string_view::npos) ||
                (after != std::string_view::npos &&
                 boundaries.find(description[after]) == std::string_view::npos))
                continue;
            // A decimal or version component is not a whole side.
            if ((before != std::string_view::npos && before > 0 && description[before] == '.' &&
                 digits.find(description[before - 1]) != std::string_view::npos) ||
                (after != std::string_view::npos && after + 1 < description.size() &&
                 description[after] == '.' &&
                 digits.find(description[after + 1]) != std::string_view::npos))
                continue;
            const auto start = before == std::string_view::npos ? 0 : before + 1;
            const char* data = description.data();
            uint32_t width{};
            uint32_t height{};
            if (std::from_chars(data + start, data + left + 1, width).ec != std::errc{} ||
                std::from_chars(data + right, data + description.size(), height).ec != std::errc{})
                continue;
            // Conflicting dimensions anywhere in the two copies are ambiguous.
            if (width <= 1 || height <= 1 ||
                map.size != std::to_string(width - 1) + "x" + std::to_string(height - 1))
                return;
            named_size = std::to_string(width) + "x" + std::to_string(height);
        }
    }
    if (!named_size.empty())
        map.size = std::move(named_size);
}

/// Points the stored base at the game being played when the two are different titles.
///
/// An empty stored base is Total Annihilation. A demo and its full game share
/// a title, so one is left as the other. The Active tab then names that base
/// and its expansions.
///
/// @param[in,out] library the Library, after its inputs are in place
void align_playing_base(Library& library) {
    const std::string_view playing = library_game_id(library);
    if (playing.empty())
        return;
    const std::string stored = library.inputs.content.base_id.empty()
                                   ? std::string(data::content_bundles::default_base_game_id)
                                   : library.inputs.content.base_id;
    const std::vector<std::string> stored_games{stored};
    if (!formats::content_needs::package_game_refusal(stored_games, playing).empty())
        library.inputs.content.base_id = std::string(playing);
}

} // namespace

void refresh(Library& library, Inputs inputs) {
    // An older catalogue may still offer these expansions under their previous names.
    for (QueueItem& item : inputs.queue) {
        if (item.expansion && (item.key == formats::content_needs::developer_units_id ||
                               item.key == formats::content_needs::developer_tilesets_id))
            item.name = expansion_name(library.text, item.key);
    }
    library.inputs = std::move(inputs);
    library.entries.clear();
    const Inputs& in = library.inputs;
    std::map<EntryId, std::size_t> by_id;
    const auto entry_for = [&](const EntryId& id) -> Entry& {
        const auto [found, added] = by_id.emplace(id, library.entries.size());
        if (added) {
            Entry entry;
            entry.id = id;
            library.entries.push_back(std::move(entry));
        }
        return library.entries[found->second];
    };
    std::map<const MapLine*, std::string> matched_sizes;
    for (Listing& listing : library.inputs.listings) {
        Entry& entry = entry_for({listing.registry, listing.kind, listing.key});
        if (entry.listing != nullptr)
            continue;
        entry.listing = &listing;
        if (listing.kind != Kind::map_pack)
            continue;
        const InstalledMaps* pack = installed_pack(library, entry);
        for (MapLine& map : listing.maps) {
            const MapLine* local = pack != nullptr ? installed_map(*pack, map) : nullptr;
            reconcile_map_size(
                map,
                listing.maps.size() == 1 ? std::string_view(listing.summary) : std::string_view{},
                local
            );
            if (local != nullptr)
                matched_sizes.emplace(local, map.size);
        }
    }
    for (InstalledMaps& pack : library.inputs.map_packs) {
        for (MapLine& map : pack.maps) {
            if (const auto found = matched_sizes.find(&map); found != matched_sizes.end())
                map.size = std::move(found->second);
            else
                reconcile_map_size(map, {}, nullptr);
        }
    }
    for (const Installed& installed : in.installed) {
        Entry& entry = entry_for({installed.registry, installed.kind, installed.key});
        if (entry.installed == nullptr)
            entry.installed = &installed;
    }
    for (const UpdateNote& update : in.updates) {
        const auto found = by_id.find({update.registry, update.kind, update.key});
        if (found == by_id.end())
            continue;
        Entry& entry = library.entries[found->second];
        if (entry.installed != nullptr && entry.update == nullptr &&
            !update_already_in_place(library, update))
            entry.update = &update;
    }
    for (const QueueItem& item : in.queue) {
        // An expansion is drawn on the Active tab, not on a package row that
        // happens to share its key.
        if (item.expansion)
            continue;
        const auto found = by_id.find({item.registry, item.kind, item.key});
        if (found != by_id.end())
            library.entries[found->second].queued = &item;
    }
    for (Entry& entry : library.entries)
        settle_entry(library, entry);
    for (Entry& entry : library.entries) {
        if (entry.state != State::get)
            continue;
        for (const Installed& installed : in.installed) {
            if (installed.kind != entry.id.kind || installed.key != entry.id.key)
                continue;
            if (installed.registry.empty() || installed.registry == entry.id.registry)
                continue;
            const Registry* registry = find_registry(in, installed.registry);
            entry.replaces_registry_name =
                registry != nullptr ? registry->name : installed.registry;
            break;
        }
    }
    align_playing_base(library);
    note_content(library);
    adopt_downloaded_expansions(library);
    if (library.inputs.content.expansion_cleared)
        library.expansion_note = true;
    ensure_base_game(library);
    ensure_built_in_languages(library);
    ensure_built_in_brain(library);
    ensure_built_in_layout(library);
    // An installer or expansion in the catalogue has no package row. Count
    // only distinct listings that can be found on this game's package tabs.
    const std::string_view playing = library_game_id(library);
    for (Registry& registry : library.inputs.registries) {
        registry.packages = static_cast<std::size_t>(
            std::count_if(library.entries.begin(), library.entries.end(), [&](const Entry& entry) {
                return entry.listing != nullptr && entry.id.registry == registry.id &&
                       entry_fits(entry, playing);
            })
        );
    }
    recompute(library);
}

void set_tab(Library& library, Tab tab) {
    library.tab = tab;
    recompute(library);
}

void set_filter(Library& library, Filter filter) {
    library.filters[static_cast<std::size_t>(library.tab)] = filter;
    recompute(library);
}

Filter shown_filter(const Library& library) {
    return library.filters[static_cast<std::size_t>(library.tab)];
}

void set_tag(Library& library, std::string_view tag) {
    library.tag = tag;
    recompute(library);
}

void set_query(Library& library, std::string_view query) {
    library.query = capped_query(query);
    recompute(library);
}

void select(Library& library, const EntryId& id) {
    update_visible(library);
    for (const std::size_t index : library.visible) {
        if (library.entries[index].id == id) {
            library.selected = id;
            break;
        }
    }
    settle_selection(library);
}

void move_selection(Library& library, int delta) {
    update_visible(library);
    if (library.visible.empty()) {
        settle_selection(library);
        return;
    }
    std::optional<std::size_t> at;
    if (library.selected) {
        for (std::size_t row = 0; row < library.visible.size(); ++row)
            if (library.entries[library.visible[row]].id == *library.selected)
                at = row;
    }
    if (!at) {
        settle_selection(library);
        return;
    }
    const auto last = static_cast<int64_t>(library.visible.size()) - 1;
    const int64_t row = std::clamp(static_cast<int64_t>(*at) + delta, int64_t{0}, last);
    library.selected = library.entries[library.visible[static_cast<std::size_t>(row)]].id;
}

void open_details(Library& library) {
    recompute(library);
    library.details_open = library.selected.has_value();
}

void close_details(Library& library) {
    recompute(library);
    library.details_open = false;
}

const Entry* find_entry(const Library& library, const EntryId& id) {
    for (const Entry& entry : library.entries)
        if (entry.id == id)
            return &entry;
    return nullptr;
}

const Entry* selected_entry(const Library& library) {
    if (!library.selected)
        return nullptr;
    return find_entry(library, *library.selected);
}

std::string_view entry_name(const Entry& entry) {
    if (is_built_in_brain(entry.id) || is_built_in_language(entry.id) ||
        is_built_in_layout(entry.id))
        return entry.shown_name;
    if (is_base_game(entry.id))
        return entry.shown_name.empty() ? words::no_mod : std::string_view(entry.shown_name);
    if (entry.listing != nullptr)
        return entry.listing->name;
    if (entry.installed != nullptr)
        return entry.installed->name;
    return entry.id.key;
}

bool works_with_played(const Inputs& inputs, const MutatorFacts& facts) {
    return layout_fits_played(inputs, facts.works_with);
}

std::string_view entry_summary(const Entry& entry) {
    if (is_built_in_brain(entry.id) || is_built_in_language(entry.id) ||
        is_built_in_layout(entry.id))
        return entry.shown_summary;
    if (is_base_game(entry.id))
        return entry.shown_summary;
    if (entry.listing != nullptr && !entry.listing->summary.empty())
        return entry.listing->summary;
    if (entry.installed != nullptr)
        return entry.installed->description;
    return {};
}

const std::vector<std::string>* tags_of(const Entry& entry) {
    if (entry.id.kind == Kind::mutator)
        return mutator_tag_list(entry);
    if (entry.id.kind == Kind::brain) {
        if (const BrainFacts* facts = brain_facts(entry))
            return &facts->tags;
        return nullptr;
    }
    if (entry.id.kind == Kind::key_layout) {
        if (const KeyLayoutFacts* facts = key_facts(entry))
            return &facts->tags;
        return nullptr;
    }
    if (entry.listing != nullptr)
        return &entry.listing->tags;
    return nullptr;
}

namespace {

/// Lists the tags of the entries a tab shows under its filter, in the tab's
/// order, as tags_in_tab does before it puts the world tags last.
///
/// @param library the Library
/// @return each tag and its count
std::vector<std::pair<std::string, std::size_t>> tags_in_tab_order(const Library& library) {
    const std::vector<bool> kept = kept_by_filter(library, shown_filter(library));
    std::map<std::string, std::size_t> counts;
    for (std::size_t index = 0; index < library.entries.size(); ++index) {
        if (!kept[index])
            continue;
        const std::vector<std::string>* tags = tags_of(library.entries[index]);
        if (tags == nullptr)
            continue;
        for (const std::string& tag : *tags)
            ++counts[tag];
    }
    if (library.tab != Tab::mutators && library.tab != Tab::brains && library.tab != Tab::keys)
        return {counts.begin(), counts.end()};
    std::vector<std::pair<std::string, std::size_t>> ordered;
    if (library.tab == Tab::keys) {
        for (const std::string_view id : key_tag_ids) {
            const auto found = counts.find(std::string(id));
            if (found == counts.end())
                continue;
            ordered.push_back(*found);
            counts.erase(found);
        }
        for (const auto& counted : counts)
            ordered.push_back(counted);
        return ordered;
    }
    if (library.tab == Tab::brains) {
        for (const std::string_view id : formats::oabrain::brain_tags) {
            const auto found = counts.find(std::string(id));
            if (found == counts.end())
                continue;
            ordered.push_back(*found);
            counts.erase(found);
        }
        for (const auto& counted : counts)
            ordered.push_back(counted);
        return ordered;
    }
    for (const std::string_view id : kit::tag_ids) {
        const auto found = counts.find(std::string(id));
        if (found == counts.end())
            continue;
        ordered.push_back(*found);
        counts.erase(found);
    }
    for (const auto& counted : counts)
        ordered.push_back(counted);
    return ordered;
}

} // namespace

std::vector<std::pair<std::string, std::size_t>> tags_in_tab(const Library& library) {
    std::vector<std::pair<std::string, std::size_t>> tags = tags_in_tab_order(library);
    std::stable_partition(tags.begin(), tags.end(), [](const auto& counted) {
        return !world_tag(counted.first);
    });
    return tags;
}

std::size_t filter_count(const Library& library, Filter filter) {
    const std::vector<bool> kept = kept_by_filter(library, filter);
    return static_cast<std::size_t>(std::count(kept.begin(), kept.end(), true));
}

std::string filter_caption(const Library& library, Filter filter) {
    return filled(
        library.text,
        words::filter_with_count,
        {{"filter", filter_text(filter, library.text)},
         {"count", std::to_string(filter_count(library, filter))}}
    );
}

std::size_t update_count(const Library& library) {
    const std::string_view playing = library_game_id(library);
    return static_cast<std::size_t>(
        std::count_if(library.entries.begin(), library.entries.end(), [&](const Entry& entry) {
            return entry.state == State::update && entry.can_act && entry_fits(entry, playing);
        })
    );
}

std::size_t updates_shown(const Library& library) {
    return static_cast<std::size_t>(
        std::count_if(library.visible.begin(), library.visible.end(), [&](std::size_t index) {
            return library.entries[index].state == State::update;
        })
    );
}

ActiveSetup active_setup(const Library& library) {
    const TextHooks& text = library.text;
    const Inputs& inputs = library.inputs;
    ActiveSetup setup;

    const bool unloaded = library.content.unload_mod;
    const Entry* playing = nullptr;
    if (!unloaded) {
        for (const Entry& entry : library.entries)
            if (entry.id.kind == Kind::mod && entry.installed != nullptr &&
                entry.installed->playing) {
                playing = &entry;
                break;
            }
    }
    if (playing != nullptr) {
        setup.mod_name = entry_name(*playing);
        setup.mod_version = version_text(*playing->installed, text);
        setup.mod_release =
            release_text(playing->installed->version, playing->installed->revision, text);
        setup.mod_badge = badge_of(*playing);
        setup.mod_author = author_byline(author_of(*playing), text);
        setup.mod_state = std::string(shown(text, words::status_playing));
    } else if (!unloaded && inputs.playing_mod) {
        setup.mod_name = inputs.playing_mod->name;
        setup.mod_version = inputs.playing_mod->version;
        setup.mod_release = inputs.playing_mod->version;
        if (inputs.playing_mod->badge)
            setup.mod_badge = &*inputs.playing_mod->badge;
        setup.mod_state = std::string(shown(text, words::status_playing));
    }
    if (unloaded || (playing == nullptr && !inputs.playing_mod)) {
        const ActiveContent face = active_content(library);
        setup.base_title = std::string(shown(text, words::no_mod));
        setup.base_look = filled(text, words::active_as_made, {{"game", face.name}});
        setup.mod_line = shown(text, words::no_mod);
    } else if (setup.mod_version.empty()) {
        setup.mod_line = setup.mod_name;
    } else {
        setup.mod_line = filled(
            text, words::active_package, {{"name", setup.mod_name}, {"version", setup.mod_version}}
        );
    }

    const LanguageInUse& language = inputs.language;
    const bool built_in = language.pack.empty();
    if (!language.name.empty())
        setup.language_name = language.name;
    else if (!language.pack.empty())
        setup.language_name = language.pack;
    else
        setup.language_name = std::string(shown(text, words::language_english));
    if (!language.english.empty() && language.english != setup.language_name)
        setup.language_english = language.english;
    if (!language.pack.empty() && language.pack != setup.language_name &&
        language.pack != setup.language_english)
        setup.language_pack = language.pack;
    if (built_in) {
        setup.language_note = std::string(shown(text, words::registry_built_in));
    } else if (const Entry* used = language_in_use(library)) {
        std::string shown_version = language.version;
        int64_t shown_revision = language.revision;
        if (used->installed != nullptr) {
            if (!used->installed->version.empty())
                shown_version = used->installed->version;
            if (used->installed->revision > 0)
                shown_revision = used->installed->revision;
        }
        setup.language_version = release_text(shown_version, shown_revision, text);
        setup.language_badge = badge_of(*used);
        if (used->listing != nullptr && used->listing->coverage)
            setup.language_coverage = coverage_line(text, *used->listing->coverage);
    } else if (!language.version.empty() || language.revision > 0) {
        setup.language_version = release_text(language.version, language.revision, text);
    }
    if (!language.pack.empty()) {
        setup.language_line = language.version.empty()
                                  ? language.pack
                                  : filled(
                                        text,
                                        words::active_package,
                                        {{"name", language.pack}, {"version", language.version}}
                                    );
    } else {
        setup.language_line =
            filled(text, words::active_language_built_in, {{"language", setup.language_name}});
    }

    const std::string_view shown_game = library_game_id(inputs);
    for (const InstalledMaps& pack : inputs.map_packs) {
        if (!map_pack_fits(pack, shown_game))
            continue;
        EntryId pack_id;
        if (!pack.key.empty()) {
            for (const Entry& entry : library.entries) {
                if (entry.id.kind == Kind::map_pack && entry.id.key == pack.key &&
                    entry.id.registry == pack.registry) {
                    pack_id = entry.id;
                    break;
                }
            }
        }
        if (pack_id.key.empty()) {
            for (const Entry& entry : library.entries) {
                if (entry.id.kind == Kind::map_pack && entry_name(entry) == pack.name) {
                    pack_id = entry.id;
                    break;
                }
            }
        }
        for (const MapLine& map : pack.maps) {
            // A mission is played from the campaign pages, not from a map list.
            if (map.mission)
                continue;
            ActiveMap line;
            line.name = map.name;
            line.players = filled(
                text,
                map.players == 1 ? words::active_players_one : words::active_players_many,
                {{"count", std::to_string(map.players)}}
            );
            line.size = map.size;
            line.description = map.description;
            line.line = filled(
                text,
                words::active_map,
                {{"map", line.name}, {"players", line.players}, {"size", line.size}}
            );
            line.pack_name = pack.name;
            line.pack_id = pack_id;
            if (map.preview && !map.preview->rgba.empty())
                line.preview = &*map.preview;
            // One map in the pack: the title is the way to the pack, so the
            // From line would only repeat a name the tile already shows.
            if (pack.maps.size() > 1)
                line.from = filled(text, words::active_from_pack, {{"pack", pack.name}});
            setup.maps.push_back(std::move(line));
        }
    }
    std::stable_sort(
        setup.maps.begin(), setup.maps.end(), [](const ActiveMap& left, const ActiveMap& right) {
            const std::string left_name = folded(left.name);
            const std::string right_name = folded(right.name);
            if (left_name != right_name)
                return left_name < right_name;
            return folded(left.pack_name) < folded(right.pack_name);
        }
    );

    const Entry* playing_layout = nullptr;
    for (const Entry& candidate : library.entries) {
        if (layout_in_use(library, candidate)) {
            playing_layout = &candidate;
            break;
        }
    }
    if (playing_layout != nullptr) {
        setup.keys_name = std::string(entry_name(*playing_layout));
        setup.keys_id = playing_layout->id;
        uint32_t own = 0;
        if (const KeyLayoutFacts* facts = key_facts(*playing_layout))
            own = facts->own_changes;
        if (own == 0)
            own = !inputs.keys_for_mod.empty() ? inputs.keys_for_mod_own : inputs.keys_own_changes;
        setup.keys_line = own_changes_line(own, text);
        if (!inputs.keys_for_mod.empty()) {
            const std::string mod =
                inputs.played.name.empty() ? inputs.played.id : inputs.played.name;
            const std::string layout_name =
                inputs.keys_for_mod_name.empty() ? setup.keys_name : inputs.keys_for_mod_name;
            if (!mod.empty() && !layout_name.empty()) {
                setup.keys_with =
                    filled(text, words::keys_with_mod, {{"mod", mod}, {"name", layout_name}});
            }
        }
        setup.keys_badge = std::string(shown(
            text,
            is_built_in_layout(playing_layout->id) ? words::registry_built_in : words::chip_using
        ));
    }
    return setup;
}

bool can_switch(const Library& library) noexcept {
    return !library.inputs.in_match && !library.inputs.mod_from_command_line;
}

namespace {

/// Tells whether an entry is the one being removed or rolled back.
///
/// @param library the Library
/// @param entry the entry
/// @return true while its package is changed
bool changing(const Library& library, const Entry& entry) {
    const std::optional<PackageChange>& change = library.inputs.changing;
    return change && change->kind == entry.id.kind && change->key == entry.id.key &&
           change->registry == entry.id.registry;
}

/// Makes the buttons an entry offers while its package is not being changed.
///
/// @param library the Library
/// @param entry the entry
/// @return the buttons, in the order they show
std::vector<ActionButton> offered_actions(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    const bool in_match = library.inputs.in_match;
    const QueueItem* item = entry.queued;
    std::vector<ActionButton> buttons;
    const auto add = [&](Action action, bool enabled) {
        buttons.push_back({action, enabled, std::string(action_text(action, text))});
    };
    // The last buttons of every package: what an installed one offers, and
    // the page of one a registry lists.
    const auto add_common = [&] {
        if (entry.installed != nullptr) {
            add(Action::uninstall, uninstall_step(library, entry) != UninstallStep::off);
            add(Action::open_folder, true);
        }
        if (entry.listing != nullptr && !entry.listing->homepage.empty())
            add(Action::homepage, true);
    };
    // The base game is not a package. While it is played it offers nothing;
    // while a mod is, PLAY NOW follows SWITCH OFF's rule and does its work.
    if (is_base_game(entry.id)) {
        if (entry.state != State::playing)
            add(Action::play_now, can_switch(library));
        return buttons;
    }
    // A built-in language is not a package. USE NOW switches to it; the one
    // in use offers nothing, and neither is downloaded or uninstalled.
    if (is_built_in_language(entry.id)) {
        if (entry.state != State::playing)
            add(Action::use_now, true);
        return buttons;
    }
    // The built-in computer player is not a package. It is not got, updated
    // or uninstalled. USE BY DEFAULT hands new computer seats back to it.
    if (is_built_in_brain(entry.id)) {
        if (!entry.is_default)
            add(Action::use_by_default, true);
        if (library.inputs.brain_lab_offered)
            add(Action::open_brain_lab, !in_match);
        return buttons;
    }
    // A brain is got, made the default, checked, uninstalled and opened.
    // Nothing seats it, and a brain that does not fit still offers GET.
    if (entry.id.kind == Kind::brain) {
        if (entry.state == State::get || entry.state == State::update) {
            if (item != nullptr && pending(item->phase))
                add(Action::cancel, true);
            else if (item != nullptr && item->phase == Phase::failed && item->retryable)
                add(Action::retry, entry.can_act);
            else
                add(entry.state == State::get ? Action::get : Action::update, entry.can_act);
        }
        if (entry.installed != nullptr && !entry.is_default)
            add(Action::use_by_default, true);
        if (entry.installed != nullptr && library.inputs.brain_lab_offered)
            add(Action::open_brain_lab, !in_match);
        const BrainFacts* brain = brain_facts(entry);
        if (entry.installed != nullptr && brain != nullptr && brain->verdict) {
            const bool checking = brain->verdict->state == Verdict::State::checking;
            add(Action::check_with_mod, !in_match && !checking);
        }
        add_common();
        return buttons;
    }
    // OA default is not a package. USE asks while another layout is in use.
    // EDIT KEYS… is offered while it is the one in use.
    if (is_built_in_layout(entry.id)) {
        if (layout_in_use(library, entry))
            add(Action::edit_keys, true);
        else
            add(Action::use_layout, true);
        return buttons;
    }
    // A layout is got, used, edited, uninstalled and opened. Nothing plays
    // it and nothing rolls it back. GET stays on when it does not fit.
    if (entry.id.kind == Kind::key_layout) {
        if (entry.state == State::get || entry.state == State::update) {
            if (item != nullptr && pending(item->phase))
                add(Action::cancel, true);
            else if (item != nullptr && item->phase == Phase::failed && item->retryable)
                add(Action::retry, entry.can_act);
            else
                add(entry.state == State::get ? Action::get : Action::update, entry.can_act);
        }
        if (entry.installed != nullptr) {
            if (layout_in_use(library, entry))
                add(Action::edit_keys, true);
            else
                add(Action::use_layout, true);
        }
        add_common();
        return buttons;
    }
    // A mutator is got, checked, uninstalled and opened. Nothing switches it on.
    // GET WITH takes GET's place when the plan brings a prerequisite, or is
    // blocked before the mutator itself can be the only download.
    if (entry.id.kind == Kind::mutator) {
        if (entry.state == State::get || entry.state == State::update) {
            if (item != nullptr && pending(item->phase))
                add(Action::cancel, true);
            else if (item != nullptr && item->phase == Phase::failed && item->retryable)
                add(Action::retry, entry.can_act);
            else if (entry.state == State::update)
                add(Action::update, entry.can_act);
            else {
                const GetPlan plan = get_plan(library, entry);
                const bool ends_with_self = !plan.steps.empty() && plan.steps.back().id == entry.id;
                std::size_t extras = 0;
                std::string lead;
                if (ends_with_self) {
                    extras = plan.steps.size() - 1;
                    lead = plan.steps.front().name;
                } else if (!plan.steps.empty()) {
                    extras = plan.steps.size() + (plan.blocked.empty() ? 0 : 1);
                    lead = plan.steps.front().name;
                } else {
                    extras = 1;
                    lead = entry.needs_missing.empty() ? std::string(entry_name(entry))
                                                       : entry.needs_missing;
                }
                const bool brings = extras > 0 || (!plan.blocked.empty() && !ends_with_self);
                if (!brings)
                    add(Action::get, entry.can_act);
                else {
                    const std::string caption =
                        extras <= 1 ? filled(text, words::action_get_with, {{"name", lead}})
                                    : filled(
                                          text,
                                          words::action_get_with_more,
                                          {{"count", std::to_string(extras)}}
                                      );
                    buttons.push_back({Action::get_with, plan.blocked.empty(), caption});
                }
            }
        }
        const MutatorFacts* mutator = mutator_facts(entry);
        if (entry.installed != nullptr && mutator != nullptr && mutator->verdict) {
            const bool checking = mutator->verdict->state == Verdict::State::checking;
            add(Action::check_with_mod, !in_match && !checking);
        }
        add_common();
        return buttons;
    }
    const ContentLines lines = content_lines(library, entry);
    if (!lines.turn_on.empty()) {
        buttons.push_back(
            {Action::turn_on,
             true,
             filled(text, words::action_turn_on, {{"name", lines.turn_on_name}})}
        );
    }
    if (entry.state == State::get || entry.state == State::update) {
        if (item != nullptr && pending(item->phase))
            add(Action::cancel, true);
        else if (item != nullptr && item->phase == Phase::failed && item->retryable)
            add(Action::retry, entry.can_act);
        else
            add(entry.state == State::get ? Action::get : Action::update, entry.can_act);
    }
    const Installed* installed = entry.installed;
    // The mod being played switches off where another mod plays now: the
    // game then plays none.
    if (installed != nullptr && entry.id.kind == Kind::mod) {
        if (installed->playing)
            add(Action::switch_off, can_switch(library));
        else
            add(Action::play_now, can_switch(library) && !lines.blocks_play);
    }
    if (installed != nullptr && entry.id.kind == Kind::language && !installed->in_use)
        add(Action::use_now, !lines.blocks_play);
    if (installed != nullptr && installed->kept)
        add(Action::roll_back,
            !in_match && !library.inputs.changing &&
                (item == nullptr || item->phase != Phase::installing));
    add_common();
    return buttons;
}

} // namespace

std::vector<ActionButton> entry_actions(const Library& library, const Entry& entry) {
    std::vector<ActionButton> buttons = offered_actions(library, entry);
    if (changing(library, entry))
        for (ActionButton& button : buttons)
            button.enabled = false;
    return buttons;
}

bool can_check_now(const Library& library) noexcept {
    const Inputs& inputs = library.inputs;
    return inputs.can_check && !inputs.checking && !inputs.in_match;
}

std::vector<Fact> facts(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    const Listing* listing = entry.listing;
    const Installed* installed = entry.installed;
    std::vector<Fact> list;
    // The base game is not a package: its details are its summary alone.
    // The built-in computer player names its levels, which it does not have
    // in every game, and that it works with any mod, and nothing else.
    if (is_base_game(entry.id) || is_built_in_language(entry.id))
        return list;
    if (is_built_in_layout(entry.id)) {
        append_key_facts(library, entry, list);
        return list;
    }
    if (is_built_in_brain(entry.id)) {
        const auto* game = platform::find_game(library.inputs.base_game);
        if (game == nullptr || game->built_in_brain_levels) {
            const std::string levels = join_names(
                text,
                {std::string(shown(text, words::level_easy)),
                 std::string(shown(text, words::level_medium)),
                 std::string(shown(text, words::level_hard))}
            );
            list.push_back(fact_of(shown(text, words::fact_levels), levels, levels, Mark::none));
        }
        const std::string any(shown(text, words::works_with_any));
        list.push_back(fact_of(shown(text, words::fact_works_with), any, any, Mark::none));
        return list;
    }

    const ContentLines lines = content_lines(library, entry);
    bool games_written = false;
    bool expansions_written = false;
    const auto write_games = [&] {
        if (games_written || lines.games.empty())
            return;
        list.push_back(
            fact_of(shown(text, words::fact_games), lines.games, lines.games, lines.games_mark)
        );
        games_written = true;
    };
    const auto write_expansions = [&] {
        if (expansions_written || lines.expansions.empty())
            return;
        list.push_back(fact_of(
            shown(text, words::fact_needs),
            lines.expansions,
            lines.expansions,
            lines.expansions_mark
        ));
        expansions_written = true;
    };

    // A key layout says what it does before which copy it is.
    if (entry.id.kind == Kind::key_layout)
        append_key_facts(library, entry, list);

    // Which version is installed and which is newest, and who made it: each
    // left out when it has nothing to say.
    if (installed != nullptr) {
        const std::string release = release_text(installed->version, installed->revision, text);
        if (!release.empty())
            list.push_back(
                fact_of(shown(text, words::fact_installed), release, release, Mark::none)
            );
    }
    if (listing != nullptr) {
        const std::string release = release_text(listing->version, listing->revision, text);
        if (!release.empty())
            list.push_back(fact_of(shown(text, words::fact_latest), release, release, Mark::none));
    }
    std::string author = author_of(entry);
    if (package_maker(author) == PackageMaker::developer)
        author = shown(text, words::developer);
    if (!author.empty())
        list.push_back(fact_of(shown(text, words::fact_author), author, author, Mark::none));

    if (entry.id.kind == Kind::mutator) {
        append_mutator_facts(library, entry, list);
        if (entry.id.registry.empty()) {
            const std::string own(shown(text, words::from_own));
            list.push_back(fact_of(shown(text, words::fact_from), own, own, Mark::none));
        } else if (entry.not_reviewed) {
            const std::string from =
                filled(text, words::from_not_reviewed, {{"registry", entry.registry_name}});
            list.push_back(fact_of(shown(text, words::fact_from), from, from, Mark::warn));
        } else {
            list.push_back(fact_of(
                shown(text, words::fact_from), entry.registry_name, entry.registry_name, Mark::none
            ));
        }
        return list;
    }

    if (entry.id.kind == Kind::brain) {
        append_brain_facts(library, entry, list);
        if (listing != nullptr) {
            const std::string size = size_text(listing->size, text);
            if (entry.update != nullptr) {
                const std::string download = size_text(entry.update->size, text);
                list.push_back(fact_of(
                    shown(text, words::fact_size),
                    filled(
                        text, words::size_with_download, {{"size", size}, {"download", download}}
                    ),
                    filled(text, words::size_download_short, {{"download", download}}),
                    Mark::none
                ));
            } else {
                list.push_back(fact_of(shown(text, words::fact_size), size, size, Mark::none));
            }
        }
        if (entry.id.registry.empty()) {
            const std::string own(shown(text, words::from_own));
            list.push_back(fact_of(shown(text, words::fact_from), own, own, Mark::none));
        } else if (entry.not_reviewed) {
            const std::string from =
                filled(text, words::from_not_reviewed, {{"registry", entry.registry_name}});
            list.push_back(fact_of(shown(text, words::fact_from), from, from, Mark::warn));
        } else {
            list.push_back(fact_of(
                shown(text, words::fact_from), entry.registry_name, entry.registry_name, Mark::none
            ));
        }
        return list;
    }

    if (entry.id.kind == Kind::key_layout) {
        if (listing != nullptr) {
            const std::string size = size_text(listing->size, text);
            if (entry.update != nullptr) {
                const std::string download = size_text(entry.update->size, text);
                list.push_back(fact_of(
                    shown(text, words::fact_size),
                    filled(
                        text, words::size_with_download, {{"size", size}, {"download", download}}
                    ),
                    filled(text, words::size_download_short, {{"download", download}}),
                    Mark::none
                ));
            } else {
                list.push_back(fact_of(shown(text, words::fact_size), size, size, Mark::none));
            }
        }
        if (entry.id.registry.empty()) {
            const std::string own(shown(text, words::from_own));
            list.push_back(fact_of(shown(text, words::fact_from), own, own, Mark::none));
        } else if (entry.not_reviewed) {
            const std::string from =
                filled(text, words::from_not_reviewed, {{"registry", entry.registry_name}});
            list.push_back(fact_of(shown(text, words::fact_from), from, from, Mark::warn));
        } else {
            list.push_back(fact_of(
                shown(text, words::fact_from), entry.registry_name, entry.registry_name, Mark::none
            ));
        }
        return list;
    }

    if (listing != nullptr) {
        const std::string size = size_text(listing->size, text);
        if (entry.update != nullptr) {
            const std::string download = size_text(entry.update->size, text);
            list.push_back(fact_of(
                shown(text, words::fact_size),
                filled(text, words::size_with_download, {{"size", size}, {"download", download}}),
                filled(text, words::size_download_short, {{"download", download}}),
                Mark::none
            ));
        } else {
            list.push_back(fact_of(shown(text, words::fact_size), size, size, Mark::none));
        }

        if ((listing->base.empty() && listing->kind == Kind::mod) ||
            listing->base == library.inputs.base_game) {
            const std::string base = base_game_words(library.inputs, text);
            const std::string brief = library.inputs.base_game == supported_base
                                          ? std::string(shown(text, words::base_supported_short))
                                          : base;
            list.push_back(fact_of(shown(text, words::fact_base), base, brief, Mark::none));
        } else if (!listing->base.empty()) {
            list.push_back(
                fact_of(shown(text, words::fact_base), listing->base, listing->base, Mark::warn)
            );
        }
        write_games();

        if (const std::optional<formats::oamod::EngineRange> range =
                formats::oamod::parse_engine_range(listing->requires_engine)) {
            const bool met = formats::oamod::engine_range_met(*range, library.inputs.engine);
            list.push_back(fact_of(
                shown(text, words::fact_needs),
                filled(text, words::needs_engine, {{"range", engine_text(*range, text)}}),
                filled(
                    text, words::needs_engine_short, {{"range", engine_short_text(*range, text)}}
                ),
                met ? Mark::good : Mark::warn
            ));
        }
        write_expansions();

        if (listing->kind == Kind::mod) {
            const std::string game = std::to_string(listing->game_hacks);
            const std::string view = std::to_string(listing->view_hacks);
            std::string counts;
            std::string counts_short;
            if (listing->game_hacks == 0 && listing->view_hacks == 0 && listing->hack_ids.empty()) {
                counts = shown(text, words::hacks_none);
                counts_short = counts;
            } else {
                counts = filled(text, words::hacks_counts, {{"game", game}, {"view", view}});
                counts_short =
                    filled(text, words::hacks_counts_short, {{"game", game}, {"view", view}});
            }
            const std::vector<std::string_view> missing = missing_hacks(*listing);
            if (missing.empty()) {
                list.push_back(
                    fact_of(shown(text, words::fact_hacks), counts, counts_short, Mark::none)
                );
            } else {
                const std::string named = filled(
                    text, words::blocked_hacks, {{"hacks", missing_hacks_text(missing, text)}}
                );
                const std::string count = std::to_string(missing.size());
                list.push_back(fact_of(
                    shown(text, words::fact_hacks),
                    filled(
                        text, words::hacks_with_missing, {{"counts", counts}, {"missing", named}}
                    ),
                    filled(
                        text,
                        words::hacks_with_missing_short,
                        {{"counts", counts_short}, {"count", count}}
                    ),
                    Mark::warn
                ));
            }
        }
    }
    write_games();
    write_expansions();

    if (entry.id.kind == Kind::mod) {
        if (entry.update != nullptr && entry.installed != nullptr) {
            list.push_back(update_rules_fact(library, entry));
        } else {
            std::optional<base::sha256::Digest> rules;
            if (entry.installed != nullptr)
                rules = entry.installed->rules;
            else if (listing != nullptr)
                rules = listing->sim_hash;
            if (rules) {
                const std::string hash = rules_text(*rules);
                list.push_back(fact_of(shown(text, words::fact_rules), hash, hash, Mark::none));
            }
        }
        // A mod that carries graphics packs says how many.
        if (entry.installed != nullptr && entry.installed->bundled_packages > 0) {
            const std::size_t carried = entry.installed->bundled_packages;
            const std::string packs = filled(
                text,
                carried == 1 ? words::graphics_pack_count_one : words::graphics_pack_count,
                {{"count", std::to_string(carried)}}
            );
            list.push_back(fact_of(shown(text, words::fact_graphics), packs, packs, Mark::none));
        }
    }

    if (listing != nullptr && listing->kind == Kind::map_pack) {
        const std::string maps = map_count_text(listing->maps, text);
        const bool missions = !listing->maps.empty() && listing->maps.front().mission;
        list.push_back(fact_of(
            shown(text, missions ? words::fact_missions : words::fact_maps), maps, maps, Mark::none
        ));
    }

    if (listing != nullptr && listing->coverage) {
        const double clamped = std::clamp(*listing->coverage, 0.0, 1.0);
        const auto percent =
            static_cast<uint64_t>(clamped * static_cast<double>(percent_whole) + 0.5);
        const std::string value =
            filled(text, words::coverage_percent, {{"percent", std::to_string(percent)}});
        list.push_back(fact_of(shown(text, words::fact_coverage), value, value, Mark::none));
    }

    if (entry.id.registry.empty()) {
        const std::string own(shown(text, words::from_own));
        list.push_back(fact_of(shown(text, words::fact_from), own, own, Mark::none));
    } else if (entry.not_reviewed) {
        const std::string from =
            filled(text, words::from_not_reviewed, {{"registry", entry.registry_name}});
        list.push_back(fact_of(shown(text, words::fact_from), from, from, Mark::warn));
    } else {
        list.push_back(fact_of(
            shown(text, words::fact_from), entry.registry_name, entry.registry_name, Mark::none
        ));
    }
    if (entry.id.kind == Kind::mod)
        append_mod_key_layouts(library, entry, list);
    return list;
}

std::string status_line(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    if (is_built_in_language(entry.id))
        return std::string(shown(text, words::status_built_in_language));
    if (is_built_in_brain(entry.id)) {
        return std::string(shown(
            text, entry.is_default ? words::status_built_in_default : words::registry_built_in
        ));
    }
    if (is_built_in_layout(entry.id))
        return std::string(shown(text, words::registry_built_in));
    if (changing(library, entry))
        return std::string(shown(
            text,
            library.inputs.changing->removes ? words::status_uninstalling
                                             : words::status_rolling_back
        ));
    if (entry.queued != nullptr && entry.queued->phase != Phase::installed)
        return queue_status(*entry.queued, text);
    if (!entry.can_act)
        return entry.blocked;
    switch (entry.state) {
    case State::update: {
        const UpdateNote& update = *entry.update;
        const std::string size = size_text(update.size, text);
        const bool same_version = entry.installed->version == update.to_version;
        // A catalogue that names no revision leaves it 0: such an update
        // of the same version is no revision of it, and says so plainly.
        if (same_version && update.to_revision > 0)
            return filled(
                text,
                words::status_revision_available,
                {{"revision", std::to_string(update.to_revision)}, {"size", size}}
            );
        if (!same_version && !update.to_version.empty())
            return filled(
                text,
                words::status_version_available,
                {{"version", update.to_version}, {"size", size}}
            );
        return filled(text, words::status_update_available, {{"size", size}});
    }
    case State::installed:
    case State::playing:
        // A folder with no oamod.yaml says so in its status.
        if (entry.installed != nullptr && entry.installed->without_manifest)
            return std::string(shown(text, words::status_without_manifest));
        if (entry.id.kind == Kind::brain && entry.is_default && entry.state == State::installed)
            return std::string(shown(text, words::status_installed_default));
        // The layout in use says where it is used.
        if (entry.id.kind == Kind::key_layout && layout_in_use(library, entry)) {
            const Inputs& inputs = library.inputs;
            if (!inputs.keys_for_mod.empty() && inputs.keys_for_mod == entry.id.key)
                return filled(
                    text,
                    words::status_in_use_with,
                    {{"mod", inputs.played.name.empty() ? inputs.played.id : inputs.played.name}}
                );
            return std::string(shown(text, words::status_in_use_every_game));
        }
        return std::string(shown(
            text, entry.state == State::playing ? words::status_playing : words::status_installed
        ));
    case State::get:
        if ((entry.id.kind == Kind::mutator || entry.id.kind == Kind::brain ||
             entry.id.kind == Kind::key_layout) &&
            entry.listing != nullptr && !entry.listing->version.empty()) {
            return filled(
                text,
                words::status_not_installed_version,
                {{"version",
                  mutator_status_version(entry.listing->version, entry.listing->revision, text)}}
            );
        }
        return filled(
            text, words::status_not_installed, {{"size", size_text(entry.listing->size, text)}}
        );
    }
    return {};
}

std::string author_byline(std::string_view author, const TextHooks& text) {
    if (author.empty())
        return {};
    if (package_maker(author) == PackageMaker::developer)
        return std::string(shown(text, words::developer_byline));
    return filled(text, words::byline, {{"author", author}});
}

std::string byline(const Entry& entry, const TextHooks& text) {
    if (entry.id.kind == Kind::shader && entry.installed != nullptr)
        return author_byline(entry.installed->author, text);
    if (entry.listing == nullptr || entry.id.registry.empty())
        return {};
    return author_byline(
        entry.listing->author.empty() ? entry.listing->publisher : entry.listing->author, text
    );
}

std::string playing_note(const Library& library, const Entry& entry) {
    const TextHooks& text = library.text;
    if (entry.id.kind != Kind::mod)
        return {};
    // PLAY NOW on the base game is off for the same reason SWITCH OFF is,
    // and the note says so in the same words. While it is the one played
    // it offers nothing, so it has no note.
    if (is_base_game(entry.id)) {
        if (entry.state == State::playing || !library.inputs.mod_from_command_line)
            return {};
        return std::string(shown(text, words::note_command_line));
    }
    if (entry.installed == nullptr)
        return {};
    // While the command line chose the mod, PLAY NOW and SWITCH OFF are off,
    // and the note says why first.
    const std::string chosen = library.inputs.mod_from_command_line
                                   ? std::string(shown(text, words::note_command_line))
                                   : std::string();
    const auto after_chosen = [&chosen](std::string note) {
        if (chosen.empty() || note.empty())
            return chosen.empty() ? note : chosen;
        return chosen + " " + note;
    };
    const std::string name(entry_name(entry));
    if (entry.installed->playing) {
        const bool held = entry.queued != nullptr && entry.queued->phase == Phase::held;
        if (entry.update != nullptr || held)
            return after_chosen(filled(text, words::note_finishes, {{"name", name}}));
        return after_chosen({});
    }
    if (entry.update == nullptr)
        return after_chosen({});
    for (const Installed& installed : library.inputs.installed) {
        if (installed.kind == Kind::mod && installed.playing)
            return after_chosen(filled(
                text, words::note_playing_other, {{"playing", installed.name}, {"name", name}}
            ));
    }
    return after_chosen({});
}

std::string playing_note(const Library& library) {
    const Entry* entry = selected_entry(library);
    if (entry == nullptr)
        return {};
    return playing_note(library, *entry);
}

QueueLines queue_lines(const Library& library) {
    const TextHooks& text = library.text;
    const std::vector<QueueItem>& queue = library.inputs.queue;
    QueueLines lines;
    if (queue.empty())
        return lines;
    const std::size_t first = headline_item(queue);
    lines.first = first_queue_line(queue[first], text);
    lines.compact = compact_queue_line(queue[first], text);

    std::optional<std::size_t> next;
    std::size_t after_next = 0;
    for (std::size_t index = 0; index < queue.size(); ++index) {
        if (index == first || !pending(queue[index].phase))
            continue;
        if (!next)
            next = index;
        else
            ++after_next;
    }
    if (next) {
        const QueueItem& item = queue[*next];
        lines.second = filled(
            text,
            words::queue_then,
            {{"package", package_text(item, text)}, {"phase", phase_text(item.phase, text)}}
        );
        if (after_next != 0)
            lines.second = filled(
                text,
                words::queue_more,
                {{"line", lines.second}, {"count", std::to_string(after_next)}}
            );
    }
    return lines;
}

} // namespace oa::ui::library
