// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker's and the brain picker's lists (picker_lists.hpp). The
// mutators come from the installed folder, the catalogues' mutator entries
// and the download queue; the brains from the listing the game already
// read. A package's words are resolved for the language in use when the list
// is built, and its icon is decoded then and kept in the hold.

#include "oa/ui/oa_layer/picker_lists.hpp"

#include "oa/app/content/library.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/oamod.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/url.hpp"
#include "oa/ui/brain_picker/text.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/mutator_picker/text.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace oa::ui::oa_layer {

namespace {

namespace content = oa::app::content;
namespace library = oa::ui::library;
namespace picker = oa::ui::mutator_picker;
namespace brains = oa::ui::brain_picker;
namespace oamut = oa::formats::oamut;
namespace oabrain = oa::formats::oabrain;
namespace oamod = oa::formats::oamod;
namespace catalogue = oa::data::catalogue;
namespace mutator_library = oa::data::mutator_library;
namespace brain_library = oa::data::brain_library;

/// A toggle's off value, written as the manifest writes one.
constexpr std::string_view kOffValue = "false";
/// A toggle's on value.
constexpr std::string_view kOnValue = "true";

/// Returns one of the interface's words in the language shown.
///
/// @param context unused
/// @param english the word, in English
/// @return its translation, or the English
std::string_view shown_word(void* /*context*/, std::string_view english) {
    return oa::data::languages::interface_text(english);
}

/// Tells whether two language tags name one language.
///
/// ASCII case is ignored, and '_' is read as '-'.
///
/// @param left a tag
/// @param right a tag
/// @return true when they name one language
bool same_tag(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        unsigned char first = static_cast<unsigned char>(left[index]);
        unsigned char second = static_cast<unsigned char>(right[index]);
        if (first == '_')
            first = '-';
        if (second == '_')
            second = '-';
        if (std::tolower(first) != std::tolower(second))
            return false;
    }
    return true;
}

/// Tells whether a list holds an id.
///
/// @param ids the list
/// @param id the id
/// @return true when it does
bool holds_id(const std::vector<std::string>& ids, std::string_view id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

/// The name folded to lower case, ASCII letters only, as the brain picker sorts.
///
/// @param name the name
/// @return the folded name
std::string folded_name(std::string_view name) {
    std::string folded;
    folded.reserve(name.size());
    for (const unsigned char byte : name)
        folded.push_back(static_cast<char>(std::tolower(byte)));
    return folded;
}

/// The names a manifest's translations give, filled along the fallback chain.
struct ResolvedStrings {
    std::string name{};
    std::string description{};
    std::map<std::string, std::string> option_labels{};
    std::map<std::string, std::vector<std::string>> value_labels{};
    std::map<std::string, std::string> level_names{}; ///< a brain's levels; a mutator has none
};

/// Fills empty fields from one translation's words.
///
/// @param[in,out] into the fields filled so far
/// @param translation the translation's words
void absorb(ResolvedStrings& into, const oamut::Translation& translation) {
    if (into.name.empty())
        into.name = translation.name;
    if (into.description.empty())
        into.description = translation.description;
    for (const oamut::OptionLabel& option : translation.options) {
        if (!option.label.empty() && !into.option_labels.contains(option.id))
            into.option_labels.emplace(option.id, option.label);
    }
    for (const oamut::ValueLabels& labels : translation.labels) {
        if (!labels.labels.empty() && !into.value_labels.contains(labels.id))
            into.value_labels.emplace(labels.id, labels.labels);
    }
}

/// Fills empty fields from one brain translation, including its level names.
///
/// @param[in,out] into the fields filled so far
/// @param translation the translation
void absorb(ResolvedStrings& into, const oabrain::Translation& translation) {
    absorb(into, translation.words);
    for (const oabrain::LevelName& level : translation.levels) {
        if (!level.name.empty() && !into.level_names.contains(level.id))
            into.level_names.emplace(level.id, level.name);
    }
}

/// The language tag of a mutator's translation.
///
/// @param translation the translation
/// @return its tag
std::string_view tag_of(const oamut::Translation& translation) {
    return translation.language;
}

/// The language tag of a brain's translation.
///
/// @param translation the translation
/// @return its tag
std::string_view tag_of(const oabrain::Translation& translation) {
    return translation.words.language;
}

/// Resolves a manifest's strings for the language the interface shows.
///
/// The fallback chain is walked preferred first. Empty fields stay empty
/// here; the caller fills them from the manifest's own strings.
///
/// @param translations the manifest's translations, a mutator's or a brain's
/// @return the fields a translation gave
template <typename Translation>
ResolvedStrings resolve_strings(const std::vector<Translation>& translations) {
    ResolvedStrings resolved;
    const oa::data::languages::FallbackChain chain =
        oa::data::languages::fallback_chain(oa::data::languages::interface_language());
    for (const oa::data::languages::Language* language : chain.view()) {
        if (language == nullptr)
            continue;
        for (const Translation& translation : translations)
            if (same_tag(tag_of(translation), language->tag))
                absorb(resolved, translation);
    }
    return resolved;
}

/// A toggle's two values, off first, captioned in the language shown.
///
/// @param[out] spec the option
/// @param fallback `true` or `false`
void fill_toggle(picker::OptionSpec& spec, std::string fallback) {
    spec.type = picker::OptionSpec::Type::toggle;
    spec.values.emplace_back(kOffValue);
    spec.values.emplace_back(kOnValue);
    spec.captions.emplace_back(oa::data::languages::interface_text("Off"));
    spec.captions.emplace_back(oa::data::languages::interface_text("On"));
    spec.fallback = std::move(fallback);
}

/// Copies an installed manifest's options, a mutator's or a brain's.
///
/// @param written the manifest's options
/// @param resolved the translated labels
/// @return the options, in the manifest's order
std::vector<picker::OptionSpec>
options_of(const std::vector<oamut::Option>& written, const ResolvedStrings& resolved) {
    std::vector<picker::OptionSpec> options;
    for (const oamut::Option& option : written) {
        picker::OptionSpec spec;
        spec.id = option.id;
        if (const auto label = resolved.option_labels.find(option.id);
            label != resolved.option_labels.end())
            spec.label = label->second;
        else
            spec.label = option.label;
        if (option.type == oamut::OptionType::toggle) {
            fill_toggle(
                spec, option.toggle_default ? std::string(kOnValue) : std::string(kOffValue)
            );
        } else if (option.type == oamut::OptionType::number) {
            spec.type = picker::OptionSpec::Type::number;
            spec.least = oamod::canonical_number_text(option.minimum);
            spec.most = oamod::canonical_number_text(option.maximum);
            spec.step = oamod::canonical_number_text(option.step);
            spec.fallback = oamod::canonical_number_text(option.number_default);
        } else {
            spec.type = picker::OptionSpec::Type::choice;
            for (const oamut::ChoiceValue& value : option.values)
                spec.values.push_back(value.text);
            const auto translated = resolved.value_labels.find(option.id);
            if (translated != resolved.value_labels.end() &&
                translated->second.size() == spec.values.size())
                spec.captions = translated->second;
            else if (option.value_labels.size() == spec.values.size())
                spec.captions = option.value_labels;
            else
                spec.captions = spec.values;
            if (option.default_index < spec.values.size())
                spec.fallback = spec.values[option.default_index];
            else if (!spec.values.empty())
                spec.fallback = spec.values.front();
        }
        options.push_back(std::move(spec));
    }
    return options;
}

/// Copies a catalogue entry's options.
///
/// @param package the entry
/// @return the options, in the entry's order
std::vector<picker::OptionSpec> options_of(const catalogue::Package& package) {
    std::vector<picker::OptionSpec> options;
    for (const catalogue::OptionSummary& option : package.options) {
        picker::OptionSpec spec;
        spec.id = option.id;
        spec.label = option.label;
        if (option.type == oamut::OptionType::toggle) {
            const bool on = option.default_text == kOnValue;
            fill_toggle(spec, on ? std::string(kOnValue) : std::string(kOffValue));
        } else if (option.type == oamut::OptionType::number) {
            spec.type = picker::OptionSpec::Type::number;
            spec.least = option.minimum;
            spec.most = option.maximum;
            spec.step = option.step;
            spec.fallback = option.default_text;
        } else {
            spec.type = picker::OptionSpec::Type::choice;
            for (const catalogue::ChoiceValueText& value : option.values)
                spec.values.push_back(value.text);
            if (option.value_labels.size() == spec.values.size())
                spec.captions = option.value_labels;
            else
                spec.captions = spec.values;
            spec.fallback = option.default_text;
            if (spec.fallback.empty() && !spec.values.empty())
                spec.fallback = spec.values.front();
        }
        options.push_back(std::move(spec));
    }
    return options;
}

/// Reads a catalogue mutator's facts through the engine's reader.
///
/// @param readers the engine's readers
/// @param package the catalogue entry
/// @return the facts; empty without a reader
library::MutatorFacts facts_of(const PackageReaders& readers, const catalogue::Package& package) {
    return readers.listed_mutator != nullptr ? readers.listed_mutator(package)
                                             : library::MutatorFacts{};
}

/// Decodes an installed package's icon through the engine's reader.
///
/// @param readers the engine's readers
/// @param file the icon file
/// @return the picture; nothing when it cannot be shown, or without a reader
std::optional<library::Badge>
icon_of(const PackageReaders& readers, const std::filesystem::path& file) {
    if (readers.icon == nullptr)
        return std::nullopt;
    return readers.icon(readers.context, file);
}

/// The mods a mutator works with, in words.
///
/// `*` means any mod, and then the text stays empty so the details say so.
/// The base game's id uses the base game's name.
///
/// @param works the works-with list
/// @param sources the base game, and the mod being played, whose name is
///     used when the id matches
/// @param text how texts are looked up
/// @return the list; empty when it works with any mod
std::string works_with_names(
    const std::vector<library::WorksWith>& works,
    const MutatorListSources& sources,
    const library::TextHooks& text
) {
    std::vector<std::string> names;
    for (const library::WorksWith& item : works) {
        if (item.id == "*")
            return {};
        if (item.id == sources.base_game)
            names.emplace_back(library::shown(text, sources.base_name));
        else if (item.id == sources.played.id && !sources.played.name.empty())
            names.push_back(sources.played.name);
        else if (!item.name.empty())
            names.push_back(item.name);
        else
            names.push_back(item.id);
    }
    return library::join_names(text, names);
}

/// Why a mutator cannot be switched on: the engine, else works-with.
///
/// The works-with sentence is the inner clause. The row wraps it.
///
/// @param requirement the engine requirement as written; empty for none
/// @param facts the mutator's facts
/// @param sources the base game and the mod being played
/// @param text how texts are looked up
/// @return the reason; empty when it can be switched on
std::string unavailable_reason(
    std::string_view requirement,
    const library::MutatorFacts& facts,
    const MutatorListSources& sources,
    const library::TextHooks& text
) {
    if (!requirement.empty()) {
        const std::optional<oamod::EngineRange> range = oamod::parse_engine_range(requirement);
        const oamod::EngineVersion engine = content::this_engine_rules().engine;
        if (!range || !oamod::engine_range_met(*range, engine)) {
            const std::string shown_range =
                range ? oamod::describe_engine_range(*range) : std::string(requirement);
            return library::filled(text, library::words::blocked_engine, {{"range", shown_range}});
        }
    }
    library::Inputs probe;
    probe.played = sources.played;
    if (!sources.base_game.empty())
        probe.base_game = sources.base_game;
    if (library::works_with_played(probe, facts))
        return {};
    const std::string names = works_with_names(facts.works_with, sources, text);
    return library::filled(text, picker::words::works_with_mods, {{"names", names}});
}

/// Tells whether a mutator brings units or weapons.
///
/// @param layers the layer names
/// @return true when it does
bool brings_units(const std::vector<std::string>& layers) {
    const std::string_view units = oamut::layer_name(oamut::Layer::units);
    const std::string_view weapons = oamut::layer_name(oamut::Layer::weapons);
    for (const std::string& layer : layers)
        if (layer == units || layer == weapons)
            return true;
    return false;
}

/// The picker's clash mode for a manifest's.
///
/// @param mode the manifest's mode; empty when it names none
/// @return the picker's mode; empty when the manifest names none
std::optional<picker::Clash> clash_of(std::optional<oamut::ClashMode> mode) {
    if (!mode)
        return std::nullopt;
    if (*mode == oamut::ClashMode::add)
        return picker::Clash::add;
    return picker::Clash::replace;
}

/// The registry of a snapshot that has an id and is not conflicting.
///
/// @param snapshot the snapshot
/// @param registry the registry's id
/// @return the registry; null when the snapshot has none of that id
const content::RegistryView*
registry_of(const content::Snapshot& snapshot, std::string_view registry) {
    for (const content::RegistryView& candidate : snapshot.registries)
        if (!candidate.registry.conflicting && candidate.registry.descriptor.id == registry)
            return &candidate;
    return nullptr;
}

/// The latest queued download of a mutator, when one has not finished.
///
/// A row that names a listing registry only matches a download of that
/// registry. A row with none matches on the key alone.
///
/// @param downloads the queue, copied off its view
/// @param key the package key
/// @param registry the row's listing registry; empty matches any
/// @param name the name a player sees
/// @return the item; nothing when none is queued, or it installed or was cancelled
std::optional<library::QueueItem> queued_item(
    const std::vector<content::DownloadView>& downloads,
    std::string_view key,
    std::string_view registry,
    std::string name
) {
    const content::DownloadView* latest = nullptr;
    for (const content::DownloadView& item : downloads) {
        if (item.target.key != key || item.target.kind != catalogue::Kind::oamut)
            continue;
        if (!registry.empty() && item.target.registry != registry)
            continue;
        latest = &item;
    }
    if (latest == nullptr)
        return std::nullopt;
    const std::optional<library::QueueItem::Phase> phase = content::phase_of(latest->state);
    if (!phase || *phase == library::QueueItem::Phase::installed)
        return std::nullopt;
    library::QueueItem made;
    made.registry = latest->target.registry;
    made.kind = library::Kind::mutator;
    made.key = latest->target.key;
    made.name = std::move(name);
    made.phase = *phase;
    made.done_bytes = latest->done;
    made.total_bytes = latest->target.size;
    if (*phase == library::QueueItem::Phase::failed) {
        if (!latest->detail.empty())
            made.problem = latest->detail;
        else
            made.problem = content::failure_text(latest->failure);
    }
    return made;
}

/// Keeps a badge for a mutator id. A second call returns the first picture.
///
/// @param[in,out] hold the picker's hold
/// @param id the mutator's id
/// @param badge the picture
/// @return the stored picture
const library::Badge* keep_badge(MutatorListHold& hold, std::string_view id, library::Badge badge) {
    const auto found = hold.badge_index.find(std::string(id));
    if (found != hold.badge_index.end() && found->second < hold.badges.size())
        return &hold.badges[found->second];
    hold.badges.push_back(std::move(badge));
    hold.badge_index.emplace(std::string(id), hold.badges.size() - 1);
    return &hold.badges.back();
}

/// A badge already kept for an id.
///
/// @param hold the picker's hold
/// @param id the mutator's id
/// @return the picture; null when this opening has none yet
const library::Badge* cached_badge(const MutatorListHold& hold, std::string_view id) {
    const auto found = hold.badge_index.find(std::string(id));
    if (found == hold.badge_index.end() || found->second >= hold.badges.size())
        return nullptr;
    return &hold.badges[found->second];
}

/// Builds one catalogue listing from a mutator entry.
///
/// A base other than the one the game plays, and every hack, is cleared so
/// a GET is not blocked for a mod's reason.
///
/// @param entry the snapshot entry
/// @param package the entry's package
/// @param sources the base game, and the engine's readers
/// @return the listing
library::Listing listing_of(
    const content::Entry& entry,
    const catalogue::Package& package,
    const MutatorListSources& sources
) {
    library::Listing listing;
    listing.registry = entry.registry;
    listing.kind = library::Kind::mutator;
    listing.key = package.id;
    listing.name = package.name;
    listing.version = package.version;
    listing.revision = package.revision;
    listing.release = package.release;
    listing.publisher = package.publisher;
    listing.author = package.author;
    listing.summary = package.summary;
    listing.homepage = package.homepage;
    listing.tags = package.tags;
    listing.requires_engine = package.requires_engine_text;
    if (package.requires_base == sources.base_game)
        listing.base = package.requires_base;
    listing.size = package.size;
    listing.published = package.published;
    listing.mutator = facts_of(sources.readers, package);
    return listing;
}

/// Names each works-with entry from the mods the game lists.
///
/// An id the list does not know keeps an empty name, and the fact then says
/// the id. `*` is any mod and is left unnamed.
///
/// @param[in,out] facts the brain's facts
/// @param mods the mods the game lists
void name_works_with(library::BrainFacts& facts, const std::vector<ListedMod>& mods) {
    for (library::WorksWith& item : facts.works_with) {
        if (item.id.empty() || item.id == "*")
            continue;
        for (const ListedMod& mod : mods) {
            if (mod.id == item.id && !mod.name.empty()) {
                item.name = mod.name;
                break;
            }
        }
    }
}

/// The mods a brain works with, already in words.
///
/// An empty list and `*` say any mod, so the details do not drop the fact.
///
/// @param facts the brain's facts, its works-with names already filled
/// @param probe the game being played
/// @param text how texts are looked up
/// @return the words
std::string works_with_text(
    const library::BrainFacts& facts, const library::Inputs& probe, const library::TextHooks& text
) {
    const library::BrainWorksWith works = library::brain_works_with(probe, facts, text);
    if (works.any)
        return std::string(library::shown(text, library::words::works_with_any));
    return library::join_or(text, works.names);
}

} // namespace

library::TextHooks picker_text_hooks() {
    return library::TextHooks{nullptr, shown_word};
}

MutatorListBuilt build_mutator_inputs(MutatorListHold& hold, const MutatorListSources& sources) {
    static const std::vector<content::DownloadView> no_downloads;
    const std::vector<content::DownloadView>& downloads =
        sources.downloads != nullptr ? *sources.downloads : no_downloads;
    const content::Snapshot* snapshot = sources.snapshot;
    const PackageReaders& readers = sources.readers;
    const library::TextHooks text = picker_text_hooks();
    mutator_library::Listing installed = mutator_library::list_installed(sources.folder);

    library::Inputs library_inputs;
    library_inputs.engine = content::this_engine_rules().engine;
    library_inputs.played = sources.played;
    library_inputs.in_match = false;
    if (snapshot != nullptr) {
        for (const content::RegistryView& candidate : snapshot->registries) {
            if (!candidate.registry.enabled || candidate.registry.conflicting)
                continue;
            library::Registry registry;
            registry.id = candidate.registry.descriptor.id;
            registry.name = candidate.registry.descriptor.name;
            registry.built_in = candidate.registry.origin == oa::data::registry::Origin::built_in;
            registry.downloads_on = true;
            registry.on = true;
            library_inputs.registries.push_back(std::move(registry));
        }
        for (const content::Entry& entry : snapshot->entries) {
            if (entry.package == nullptr || entry.package->kind != catalogue::Kind::oamut)
                continue;
            library_inputs.listings.push_back(listing_of(entry, *entry.package, sources));
        }
    }
    for (const mutator_library::InstalledMutator& one : installed.mutators) {
        library::Installed shown;
        shown.kind = library::Kind::mutator;
        shown.key = one.manifest.id;
        shown.folder = one.folder;
        shown.name = one.manifest.name.empty() ? one.manifest.id : one.manifest.name;
        shown.version = oamut::version_text(one.manifest.version);
        shown.registry = one.registry;
        shown.release = one.release;
        shown.author = one.manifest.author.name;
        shown.description = one.manifest.description;
        shown.mutator = content::facts_of(one.manifest);
        library_inputs.installed.push_back(std::move(shown));
    }

    if (!hold.library)
        hold.library.emplace();
    hold.library->text = text;
    library::refresh(*hold.library, std::move(library_inputs));
    hold.library->text = text;

    for (MutatorListHold::Tracked& track : hold.tracked) {
        const content::DownloadView* found = nullptr;
        for (const content::DownloadView& item : downloads)
            if (item.item == track.queue_id)
                found = &item;
        if (found == nullptr)
            continue;
        if (const std::optional<library::QueueItem::Phase> phase = content::phase_of(found->state))
            track.phase = *phase;
        track.synthetic = false;
    }

    std::vector<std::string> ids;
    auto add_id = [&](std::string id) {
        if (id.empty() || holds_id(ids, id))
            return;
        ids.push_back(std::move(id));
    };
    const content::Snapshot* named = sources.games != nullptr ? sources.games : snapshot;
    for (const mutator_library::InstalledMutator& one : installed.mutators) {
        const std::vector<std::string> games =
            !one.supported_games.empty()
                ? one.supported_games
                : content::catalogue_mutator_games(
                      named, one.registry, one.catalogue_id, one.package_sha256
                  );
        if (sources.game.empty() || library::games_fit(games, sources.game, library::Kind::mutator))
            add_id(one.manifest.id);
    }
    for (const library::Listing& listing : hold.library->inputs.listings)
        add_id(listing.key);

    picker::Inputs inputs;
    inputs.text = text;
    for (const std::string& id : ids) {
        const mutator_library::InstalledMutator* installed_one = nullptr;
        for (const mutator_library::InstalledMutator& one : installed.mutators)
            if (one.manifest.id == id)
                installed_one = &one;
        const library::Listing* listing = library::choose_listing(*hold.library, {}, id, {});
        const catalogue::Package* package = nullptr;
        std::string picture_url;
        if (snapshot != nullptr && listing != nullptr) {
            for (const content::Entry& entry : snapshot->entries) {
                if (entry.package == nullptr || entry.registry != listing->registry ||
                    entry.package->id != listing->key ||
                    entry.package->kind != catalogue::Kind::oamut)
                    continue;
                package = entry.package;
                if (!package->badge.empty()) {
                    if (const content::RegistryView* registry =
                            registry_of(*snapshot, entry.registry);
                        registry != nullptr && registry->served_from)
                        if (const std::optional<oa::formats::url::Url> resolved =
                                oa::formats::url::resolve_reference(
                                    *registry->served_from, package->badge
                                ))
                            picture_url = oa::formats::url::url_text(*resolved);
                }
                break;
            }
        }

        const library::MutatorFacts facts = installed_one != nullptr
                                                ? content::facts_of(installed_one->manifest)
                                            : package != nullptr ? facts_of(readers, *package)
                                                                 : library::MutatorFacts{};
        const ResolvedStrings resolved = installed_one != nullptr
                                             ? resolve_strings(installed_one->manifest.strings)
                                             : ResolvedStrings{};
        picker::Mutator mutator;
        mutator.id = id;
        if (installed_one != nullptr) {
            mutator.name = !resolved.name.empty() ? resolved.name : installed_one->manifest.name;
            mutator.description = !resolved.description.empty()
                                      ? resolved.description
                                      : installed_one->manifest.description;
            mutator.version = oamut::version_text(installed_one->manifest.version);
            mutator.author = installed_one->manifest.author.name;
            mutator.options = options_of(installed_one->manifest.options, resolved);
            mutator.clashes = clash_of(installed_one->manifest.clashes);
            mutator.installed = true;
        } else if (package != nullptr) {
            mutator.name = package->name;
            mutator.description = package->summary;
            mutator.summary = package->summary;
            mutator.version = package->version;
            mutator.author = package->author;
            mutator.options = options_of(*package);
            mutator.clashes = clash_of(package->clashes);
        }
        if (mutator.name.empty())
            mutator.name = id;
        if (installed_one != nullptr && mutator.summary.empty())
            mutator.summary = mutator.description;
        mutator.tags = facts.tags;
        mutator.needs = facts.needs;
        mutator.conflicts = facts.conflicts;
        mutator.layers = facts.layers;
        mutator.brings = brings_units(mutator.layers);
        mutator.works_with_text = works_with_names(facts.works_with, sources, text);
        std::string_view requirement;
        if (installed_one != nullptr)
            requirement = installed_one->manifest.requires_engine;
        else if (package != nullptr)
            requirement = package->requires_engine_text;
        mutator.unavailable = unavailable_reason(requirement, facts, sources, text);
        if (listing != nullptr)
            mutator.listing =
                library::EntryId{listing->registry, library::Kind::mutator, listing->key};
        else if (
            installed_one != nullptr && !installed_one->registry.empty() &&
            !installed_one->catalogue_id.empty()
        )
            mutator.listing = library::EntryId{
                installed_one->registry, library::Kind::mutator, installed_one->catalogue_id
            };
        mutator.queued = queued_item(downloads, id, mutator.listing.registry, mutator.name);

        if (const library::Badge* badge = cached_badge(hold, id)) {
            mutator.badge = badge;
        } else if (
            !hold.badge_failed.contains(id) && installed_one != nullptr &&
            !installed_one->manifest.icon.empty()
        ) {
            if (std::optional<library::Badge> decoded =
                    icon_of(readers, installed_one->folder / installed_one->manifest.icon))
                mutator.badge = keep_badge(hold, id, std::move(*decoded));
            else
                hold.badge_failed.emplace(id);
        }
        if (mutator.badge == nullptr && !picture_url.empty() && listing != nullptr &&
            readers.ask_picture != nullptr && readers.cached_picture != nullptr) {
            readers.ask_picture(readers.context, listing->registry, picture_url);
            if (std::optional<library::Badge> decoded =
                    readers.cached_picture(readers.context, listing->registry, picture_url))
                mutator.badge = keep_badge(hold, id, std::move(*decoded));
        }
        inputs.mutators.push_back(std::move(mutator));
    }

    std::map<std::string, std::string> names;
    for (const picker::Mutator& mutator : inputs.mutators)
        names.emplace(mutator.id, mutator.name);
    for (picker::Mutator& mutator : inputs.mutators) {
        for (library::Prerequisite& need : mutator.needs) {
            if (!need.name.empty())
                continue;
            if (const auto found = names.find(need.id); found != names.end())
                need.name = found->second;
        }
    }
    return MutatorListBuilt{std::move(inputs), std::move(installed)};
}

std::vector<picker::Chosen>
chosen_from_resolved(std::span<const oa::data::mutators::ResolvedMutator> resolved) {
    std::vector<picker::Chosen> chosen;
    chosen.reserve(resolved.size());
    for (const oa::data::mutators::ResolvedMutator& one : resolved) {
        picker::Chosen item;
        item.id = one.manifest.id;
        item.options.reserve(one.options.size());
        for (const oa::data::mutators::LoadoutOption& option : one.options)
            item.options.emplace_back(option.id, oa::data::mutators::option_text(option));
        item.clash = clash_of(one.clashes);
        chosen.push_back(std::move(item));
    }
    return chosen;
}

std::optional<std::vector<oa::data::mutators::ResolvedMutator>> resolve_chosen(
    std::span<const picker::Chosen> set, const mutator_library::Listing& listing, std::string& error
) {
    std::vector<oa::data::mutators::ResolvedMutator> resolved;
    resolved.reserve(set.size());
    for (const picker::Chosen& one : set) {
        oa::data::mutators::MutatorChoice choice;
        choice.target = one.id;
        choice.options = one.options;
        std::optional<oa::data::mutators::ResolvedMutator> match =
            oa::data::mutators::resolve_choice(choice, listing, &error);
        if (!match) {
            if (error.empty())
                error = "the mutators could not be read";
            return std::nullopt;
        }
        if (one.clash)
            match->clashes = *one.clash == picker::Clash::add ? oamut::ClashMode::add
                                                              : oamut::ClashMode::replace;
        resolved.push_back(std::move(*match));
    }
    return resolved;
}

std::optional<std::vector<oa::data::mutators::ResolvedMutator>> resolve_shown_list(
    const mutator_library::Listing& listing,
    std::string_view id,
    std::span<const picker::Chosen> on,
    oa::data::mutators::FolderDigests* digests,
    const picker::Chosen* changed
) {
    if (id.empty())
        return std::nullopt;
    std::vector<library::Need> graph;
    graph.reserve(listing.mutators.size());
    for (const auto& installed : listing.mutators) {
        library::Need need;
        need.id = installed.manifest.id;
        for (const auto& condition : installed.manifest.requires_mutators)
            need.needs.push_back(condition.id);
        graph.push_back(std::move(need));
    }
    const std::vector<std::string> roots{std::string(id)};
    const auto closure = library::prerequisite_closure(graph, roots);
    if (closure.cyclic || closure.order.empty())
        return std::nullopt;
    if (std::ranges::find(on, id, &picker::Chosen::id) == on.end())
        on = {};
    std::vector<oa::data::mutators::ResolvedMutator> resolved;
    resolved.reserve(closure.order.size());
    for (const auto& member : closure.order) {
        const auto* installed = mutator_library::find(listing, member);
        if (!installed)
            return std::nullopt;
        const auto it = std::ranges::find(on, member, &picker::Chosen::id);
        const auto* chosen = it == on.end() ? nullptr : &*it;
        if (chosen && member == id && changed)
            chosen = changed;
        oa::data::mutators::MutatorChoice choice;
        choice.target = member;
        if (chosen)
            choice.options = chosen->options;
        auto one = oa::data::mutators::resolve_installed(choice, *installed, nullptr, digests);
        if (!one)
            return std::nullopt;
        if (chosen && chosen->clash)
            one->clashes = *chosen->clash == picker::Clash::add ? oamut::ClashMode::add
                                                                : oamut::ClashMode::replace;
        resolved.push_back(std::move(*one));
    }
    return resolved;
}

bool list_declares_maps(std::span<const oa::data::mutators::ResolvedMutator> list) {
    return !list.empty() && std::ranges::find(list.back().manifest.layers, oamut::Layer::maps) !=
                                list.back().manifest.layers.end();
}

std::vector<brains::Brain>
list_picker_brains(BrainListHold& hold, const BrainListSources& sources) {
    hold.badges.clear();
    const PackageReaders& readers = sources.readers;
    const library::TextHooks hooks = picker_text_hooks();
    library::Inputs probe;
    probe.engine = content::this_engine_rules().engine;
    probe.played = sources.played;
    probe.content.enabled = sources.expansions;
    if (!sources.base_game.empty())
        probe.base_game = sources.base_game;

    std::vector<brains::Brain> listed;
    brains::Brain built_in;
    built_in.name = std::string(library::shown(hooks, brains::words::built_in_player));
    built_in.summary = std::string(library::shown(hooks, brains::words::built_into));
    listed.push_back(std::move(built_in));
    if (sources.installed == nullptr)
        return listed;

    for (const brain_library::InstalledBrain& installed : sources.installed->brains) {
        const oabrain::Manifest& manifest = installed.manifest;
        const ResolvedStrings resolved = resolve_strings(manifest.strings);
        brains::Brain brain;
        brain.id = manifest.id;
        brain.name = resolved.name.empty() ? manifest.name : resolved.name;
        brain.version = oamut::version_text(manifest.version);
        brain.author = manifest.author.name;
        brain.description =
            resolved.description.empty() ? manifest.description : resolved.description;
        oabrain::Manifest described;
        described.description = brain.description;
        brain.summary = oabrain::summary_of(described);
        brain.tags = manifest.tags;
        for (const oabrain::Level& level : manifest.levels) {
            brains::Level made;
            made.id = level.id;
            const auto named = resolved.level_names.find(level.id);
            made.name = named != resolved.level_names.end() ? named->second : level.name;
            const auto income = static_cast<std::size_t>(level.difficulty);
            if (income < sources.level_incomes.size())
                made.difficulty = sources.level_incomes[income];
            brain.levels.push_back(std::move(made));
        }
        brain.options = options_of(manifest.options, resolved);
        brain.full_awareness = manifest.full_awareness;
        brain.network_bytes = installed.network_bytes;
        library::BrainFacts facts = content::brain_facts_of(manifest, installed.network_bytes);
        name_works_with(facts, sources.mods);
        brain.works_with_text = works_with_text(facts, probe, hooks);
        brain.unfit = library::brain_unfit_reason(probe, facts, hooks);
        if (!manifest.icon.empty()) {
            if (std::optional<library::Badge> badge =
                    icon_of(readers, installed.folder / manifest.icon)) {
                hold.badges.push_back(std::move(*badge));
                brain.badge = &hold.badges.back();
            }
        }
        listed.push_back(std::move(brain));
    }
    std::stable_sort(
        listed.begin() + 1, listed.end(), [](const brains::Brain& one, const brains::Brain& other) {
            return folded_name(one.name) < folded_name(other.name);
        }
    );
    return listed;
}

} // namespace oa::ui::oa_layer
