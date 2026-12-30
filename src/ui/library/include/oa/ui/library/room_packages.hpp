// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle room offers for the host's map pack and mutators.
#pragma once

#include "oa/netgame/transport/presence.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::ui::frontend_multiplayer {

/// The host's map pack, as its presence record names it (the map pack
/// field, tag 0x40).
struct HostPack {
    std::string id;           ///< the pack's id: the record's key
    std::string sha256;       ///< the release's SHA-256, 64 lower-case hex digits
    std::string registry_id;  ///< the id of the registry it was published in
    std::string registry_url; ///< the registry's descriptor URL; empty when the record has none
    std::string name;         ///< the pack's name; empty when the host could not send it
    std::string version;      ///< the pack's version; empty when the host could not send it
    int64_t release{};        ///< the catalogue release
};

/// Returns the host's pack from a presence record's map pack field.
///
/// @param pack the field, decoded
/// @return the pack: its key as the id and its SHA-256 as 64 lower-case hex digits
[[nodiscard]] HostPack host_pack_of(const netgame::PresenceMapPack& pack);

/// What this machine has installed of a map pack, by its id.
struct LocalPack {
    bool installed{};        ///< a pack of the id is installed
    std::string sha256;      ///< its SHA-256, 64 lower-case hex digits
    std::string registry_id; ///< the registry it came from; empty when it came from no catalogue
    int64_t release{};       ///< its catalogue release; 0 when it came from no catalogue
};

/// What the host pack's registry offers this machine.
struct Offer {
    bool registry_known{};     ///< the player has the registry: built in or added
    bool registry_enabled{};   ///< the registry is on and may be used
    bool downloads_on{};       ///< downloads from it are on, and the game has a downloads folder
    bool catalogue_loaded{};   ///< the registry's catalogue has been read
    bool listed{};             ///< the catalogue lists a map pack of the id
    std::string sha256;        ///< the listed release's SHA-256, 64 lower-case hex digits
    std::string pack_name;     ///< the listed pack's name
    std::string version;       ///< the listed pack's version; may be empty
    std::string registry_name; ///< the registry's name, as its descriptor gives it
    int64_t release{};         ///< the listed release
    uint64_t bytes{};          ///< the listed release's size, in bytes
    /// Why the listed release's map cannot be played in this machine's game,
    /// as its catalogue entry says (its base games, required expansions and
    /// compatible rows), in the words the map list uses for a greyed map, in
    /// the language shown. Empty when it can be played, and when the
    /// catalogue does not say, so the pack's files decide once it is fetched.
    std::string unplayable;
};

/// What GET MAP shows a joiner.
enum class GetMap : uint8_t {
    none,               ///< nothing: no pack map, no record, or the host's release installed
    get,                ///< the button: the host's release can be fetched
    add_registry_first, ///< the button: the registry must be added first
    other_release_get,  ///< the button: another release is installed; the host's can be fetched
    other_release_gone, ///< another release is installed; the host's is no longer offered
    gone,               ///< the host's release is not offered by a registry the player can use
    unplayable,    ///< the host's release is offered; its catalogue says this game cannot play it
    downloads_off, ///< the registry is off, or downloads from it are
    downloading,   ///< the bar: the host's release is on its way
    failed,        ///< the button: the last try failed, and says why
};

/// Decides what GET MAP shows a joiner.
///
/// In order: none when the host's map is not a pack map's name, there is no
/// record, the record's key is not the name's pack id, or the installed pack
/// has the host's SHA-256; then downloading and failed as given. For a pack
/// not installed: add_registry_first when the registry is unknown and the
/// record has its address (gone without one); downloads_off when the
/// registry or its downloads are off; downloading while a registry has no
/// catalogue read yet, as one just added; gone when its catalogue does not
/// list the id at the host's SHA-256; unplayable when the offer says why
/// this game cannot play it; else get. For another release installed:
/// unplayable when the registry offers the host's SHA-256 and says why this
/// game cannot play it, other_release_get when it offers it, else
/// other_release_gone.
///
/// @param host_map the host's map name, as its setup block carries it
/// @param host the host's map pack from its presence record; none without one
/// @param local this machine's pack of the id
/// @param offer what the registry offers
/// @param downloading a download of the host's release has not ended
/// @param failed the last download of it failed
/// @return the state
[[nodiscard]] GetMap get_map_state(
    std::string_view host_map,
    const std::optional<HostPack>& host,
    const LocalPack& local,
    const Offer& offer,
    bool downloading,
    bool failed
);

/// Returns the pack's name as GET MAP's line shows it: the catalogue's, else
/// the record's, else its id.
///
/// @param host the host's pack
/// @param offer what the registry offers
/// @return the name; valid while both are
[[nodiscard]] std::string_view pack_words(const HostPack& host, const Offer& offer);

/// Returns the line GET MAP shows for a state, in the language shown.
///
/// The pack is named as the catalogue names it, else as the record does,
/// else by its id; the registry by its name, else by its id. The words come
/// from the interface's catalogue; a field left empty drops with the space
/// before it. Unplayable is the offer's own sentence, as it is.
///
/// @param state the state
/// @param host the host's map pack
/// @param local this machine's pack of the id
/// @param offer what the registry offers
/// @param done_bytes how much of the download has arrived, in bytes
/// @param error why the last try failed
/// @return the line; empty for none
[[nodiscard]] std::string get_map_text(
    GetMap state,
    const HostPack& host,
    const LocalPack& local,
    const Offer& offer,
    uint64_t done_bytes,
    std::string_view error
);

/// Returns the button's caption, "GET MAP", in the language shown.
///
/// @return the caption
[[nodiscard]] std::string get_map_caption();

/// Tells whether a state shows the button (get, add_registry_first,
/// other_release_get and failed).
///
/// @param state the state
/// @return true when GET MAP's button shows
[[nodiscard]] bool get_map_button_shown(GetMap state) noexcept;

/// Lower-case hex digits of a host mutator's package prefix: its first eight bytes.
inline constexpr std::size_t host_mutator_prefix_digits = 16;

/// One mutator of the host's list, as its presence record names it.
struct HostMutator {
    std::string id;            ///< the mutator's id
    std::string version;       ///< the mutator's version; may be empty
    std::string sha256_prefix; ///< the package's first eight bytes, 16 lower-case hex digits
};

/// Returns one mutator of a presence record as the fetch decision reads it.
///
/// @param item the mutator, decoded
/// @return its id, version and SHA-256 prefix as 16 lower-case hex digits
[[nodiscard]] HostMutator host_mutator_of(const netgame::PresenceMutator& item);

/// The release of a mutator this machine has installed, by its id.
struct LocalMutator {
    bool installed{};    ///< a mutator of the id is installed
    std::string sha256;  ///< its package SHA-256, 64 lower-case hex digits; empty when unknown
    std::string version; ///< its version; empty when the install names none
};

/// What a registry this machine uses offers for one mutator id.
///
/// The host's list names no registry. The offer is the one the catalogues
/// chose: the host's release where a registry lists it, otherwise another
/// release of the id, otherwise the registry that is still being read or
/// that will not download.
struct MutatorOffer {
    bool registry_known{};     ///< a registry is in effect
    bool registry_usable{};    ///< that registry is on and may be used
    bool downloads_on{};       ///< downloads from it are on, and the game has a downloads folder
    bool catalogue_loaded{};   ///< that registry's catalogue has been read
    bool listed{};             ///< the catalogue lists a mutator of the id
    std::string registry_id;   ///< the registry's id
    std::string registry_name; ///< the registry's name, as its descriptor gives it
    std::string sha256;        ///< the listed release's SHA-256, 64 lower-case hex digits
    std::string name;          ///< the listed mutator's name
    std::string version;       ///< the listed mutator's version; may be empty
    int64_t release{};         ///< the listed release
    uint64_t bytes{};          ///< the listed release's size, in bytes
};

/// Whether a guest can fetch one mutator of the host's list.
enum class MutatorFetch : uint8_t {
    have,                  ///< this machine has a package whose SHA-256 starts with the prefix
    get,                   ///< the host's release can be fetched
    other_release_get,     ///< another release is installed; the host's can be fetched
    other_release_gone,    ///< another release is installed; no registry offers the host's
    gone,                  ///< no registry this machine uses offers the host's release
    downloads_off,         ///< the registry is off, or downloads from it are
    waiting_for_catalogue, ///< a usable registry's catalogue has not been read yet
    downloading,           ///< the host's release is on its way
    failed,                ///< the last try failed
};

/// Decides whether a guest can fetch one mutator of the host's list.
///
/// In order: have when the installed package's SHA-256 starts with the
/// prefix; then downloading and failed as given; downloads_off when a
/// registry is known and it or its downloads are off; waiting_for_catalogue
/// while a usable registry's catalogue has not been read; get when the
/// offer's SHA-256 starts with the prefix, or other_release_get when another
/// release is installed; other_release_gone when another release is
/// installed and no offer starts with the prefix, otherwise gone. The prefix
/// is the first 16 lower-case hex digits and nothing after them.
///
/// @param host the mutator the host plays
/// @param local this machine's mutator of the id
/// @param offer what a registry offers
/// @param downloading a download of the host's release has not ended
/// @param failed the last download of it failed
/// @return the state
[[nodiscard]] MutatorFetch mutator_fetch_state(
    const HostMutator& host,
    const LocalMutator& local,
    const MutatorOffer& offer,
    bool downloading,
    bool failed
) noexcept;

/// One mutator of the host's list, and whether this machine can fetch that release.
struct HostMutatorFetch {
    HostMutator mutator;  ///< the host's id, version and prefix
    MutatorFetch state{}; ///< what a guest can do about it
    MutatorOffer offer;   ///< the registry the decision used
    uint64_t done{};      ///< bytes of a download still running; 0 when none is
    /// Why the last try failed, in English as the queue says it. Empty when
    /// the last try did not fail. The battle room translates it.
    std::string failure;
};

/// One mutator a seated player does not have.
struct PlayerLack {
    std::string player{}; ///< the player's name
    std::string name{};   ///< the mutator's name
};

/// The line beside START: "Waiting for {player}: {name}".
///
/// @param lack the player and the mutator
/// @return the line
[[nodiscard]] std::string start_reason(const PlayerLack& lack);

/// The line in READY's place: "Ready once {name} is here".
///
/// @param name the mutator READY is waiting on
/// @return the line
[[nodiscard]] std::string guest_ready_line(std::string_view name);

/// What GET MUTATORS shows a guest, from the host's list in the host's order.
///
/// The first item that is not already here decides. `waiting_for_catalogue`
/// decides `none` until that catalogue is read, and a later item is not
/// consulted. An empty list, or one this machine already has, is `none`.
enum class GetMutators : uint8_t {
    none,          ///< no line of its own: the summary names the set
    get,           ///< the button, and the summary
    downloading,   ///< the bar, and "Getting {name}: {percent}%"
    failed,        ///< the button again, and "{name}: {problem}"
    gone,          ///< "{name}: not offered."
    downloads_off, ///< "{registry}: downloads off."
};

/// Decides what GET MUTATORS shows from each item's fetch state.
///
/// The first item that is not `have` decides, in the host's order. `get` and
/// `other_release_get` give `get`. `gone` and `other_release_gone` give
/// `gone`. `waiting_for_catalogue` gives `none`. `downloading`, `failed` and
/// `downloads_off` give the state of the same name. An empty list, or one
/// of `have` only, gives `none`.
///
/// @param states each item's fetch state, in the host's order
/// @return the state
[[nodiscard]] GetMutators get_mutators_state(std::span<const MutatorFetch> states) noexcept;

/// Returns the line GET MUTATORS shows for a state, in the language shown.
///
/// `none` and `get` have no line of their own: the summary names the set.
/// The percent is kept between 0 and 100. A known failure is a short phrase,
/// then translated. A registry left empty says that downloads are off.
///
/// @param state the state
/// @param name the mutator the deciding item names
/// @param percent how much of that download has arrived
/// @param problem why the last try failed, in English
/// @param registry the registry the deciding item used, by name or by id
/// @return the line; empty for none and get
[[nodiscard]] std::string get_mutators_text(
    GetMutators state,
    std::string_view name,
    int32_t percent,
    std::string_view problem,
    std::string_view registry
);

/// Tells whether GET MUTATORS is on the button row.
///
/// @param state the state
/// @return true for get and failed
[[nodiscard]] bool get_mutators_button_shown(GetMutators state) noexcept;

} // namespace oa::ui::frontend_multiplayer
