// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/room_loadout/room_loadout.hpp"

#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/netgame/transport/presence_codec.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

namespace oa::data::mutators {
namespace {

namespace oamut = oa::formats::oamut;

/// Tells whether an option key fits the wire.
///
/// @param key the key
/// @return true when it is 1 to 32 ascii bytes
bool wire_key(std::string_view key) noexcept {
    if (key.empty() || key.size() > netgame::presence_mutator_options_max * 4)
        return false;
    if (key.size() > 32)
        return false;
    for (const unsigned char byte : key) {
        if (byte < 0x21 || byte > 0x7e)
            return false;
    }
    return true;
}

/// Tells whether an option value fits the wire.
///
/// @param value the value
/// @return true when it is at most 32 text bytes
bool wire_value(std::string_view value) noexcept {
    if (value.size() > 32)
        return false;
    for (const unsigned char byte : value) {
        if (byte < 0x20 || byte == 0x7f)
            return false;
    }
    return true;
}

/// The manifest option of an id, or null.
///
/// @param manifest the manifest
/// @param id the option id
/// @return the option, or null
const oamut::Option*
manifest_option(const oamut::Manifest& manifest, std::string_view id) noexcept {
    for (const oamut::Option& option : manifest.options) {
        if (option.id == id)
            return &option;
    }
    return nullptr;
}

/// The host's mutators as its field names them: each one's id, version,
/// package prefix and the options that differ from the manifest's defaults.
///
/// @param chosen the mutators, top first
/// @return the first 32, each with its first eight options that fit the wire
std::vector<netgame::PresenceMutator> host_items(std::span<const ResolvedMutator> chosen) {
    std::vector<netgame::PresenceMutator> items;
    items.reserve(std::min(chosen.size(), netgame::presence_mutators_max));
    for (const ResolvedMutator& one : chosen) {
        if (items.size() >= netgame::presence_mutators_max)
            break;
        netgame::PresenceMutator item;
        item.id = one.manifest.id;
        item.version = oamut::version_text(one.manifest.version);
        std::memcpy(item.sha256_prefix.data(), one.package.data(), item.sha256_prefix.size());
        for (const LoadoutOption& option : one.options) {
            if (item.options.size() >= netgame::presence_mutator_options_max)
                break;
            const oamut::Option* defined = manifest_option(one.manifest, option.id);
            if (defined == nullptr)
                continue;
            const std::string value = option_text(option);
            if (value == option_text(default_option(*defined)))
                continue;
            if (!wire_key(option.id) || !wire_value(value))
                continue;
            netgame::PresenceMutatorOption wire;
            wire.key = option.id;
            wire.value = value;
            item.options.push_back(std::move(wire));
        }
        items.push_back(std::move(item));
    }
    return items;
}

/// One bit per mutator sent: set means Add, clear means Replace.
///
/// @param loadout the loadout, modes already in force
/// @return the mask
uint32_t clash_mask(const Loadout& loadout) noexcept {
    uint32_t mask = 0;
    const std::size_t count = loadout.entries.size() < netgame::presence_mutators_max
                                  ? loadout.entries.size()
                                  : netgame::presence_mutators_max;
    for (std::size_t at = 0; at < count; ++at) {
        if (loadout.entries[at].clashes != oamut::ClashMode::add)
            continue;
        mask |= uint32_t{1} << static_cast<unsigned>(at);
    }
    return mask;
}

} // namespace

std::string presence_options_refused(std::span<const ResolvedMutator> chosen, uint8_t* position) {
    for (std::size_t at = 0; at < chosen.size() && at < netgame::presence_mutators_max; ++at) {
        const ResolvedMutator& one = chosen[at];
        std::size_t differ = 0;
        for (const LoadoutOption& option : one.options) {
            const oamut::Option* defined = manifest_option(one.manifest, option.id);
            if (defined == nullptr)
                continue;
            if (option_text(option) == option_text(default_option(*defined)))
                continue;
            ++differ;
            if (differ > netgame::presence_mutator_options_max) {
                *position = static_cast<uint8_t>(at);
                return one.manifest.id + ": more than 8 options differ from their defaults";
            }
            if (!wire_key(option.id) || !wire_value(option_text(option))) {
                *position = static_cast<uint8_t>(at);
                return one.manifest.id + ": an option does not fit on the wire";
            }
        }
    }
    return {};
}

bool presence_accepts(const netgame::PresenceRecord& record, OversizedField oversized) noexcept {
    uint8_t bytes[netgame::presence_record_max_bytes];
    std::size_t written = 0;
    const auto error = netgame::encode_presence(record, bytes, sizeof bytes, &written);
    return error == netgame::WireError::ok ||
           (error == netgame::WireError::buffer_too_small && oversized == OversizedField::accepted);
}

uint32_t presence_host_field(
    netgame::PresenceMutators& field,
    std::span<const ResolvedMutator> chosen,
    oamut::ClashMode clash_default
) {
    const Loadout loadout = loadout_of(chosen, clash_default);
    field.digest = loadout_digest(loadout);
    field.total = static_cast<uint8_t>(std::min(chosen.size(), netgame::presence_mutators_max));
    field.held = field.total;
    field.mutators = host_items(chosen);
    return clash_mask(loadout);
}

std::optional<netgame::PresenceMutators>
presence_state_field(const RoomListState& state, PartialList partial) {
    if (state.phase == RoomMutatorPhase::none || state.total < 1 ||
        state.total > netgame::presence_mutators_max || state.held > state.total)
        return std::nullopt;
    netgame::PresenceMutators field;
    field.digest = state.digest;
    field.total = state.total;
    field.held = state.held;
    if (state.phase == RoomMutatorPhase::receiving) {
        field.lacking = partial == PartialList::lacking;
        if (field.lacking)
            return field;
    } else {
        field.index = state.index;
        field.lacking = state.phase == RoomMutatorPhase::lacking;
        field.built = state.phase == RoomMutatorPhase::built;
        field.failed = state.phase == RoomMutatorPhase::failed;
        if (field.built)
            field.layer_digest = state.folded;
    }
    constexpr uint8_t not_known = 3;
    for (uint8_t at = 0; at < state.total; ++at) {
        const uint8_t code = at < state.codes.size() ? state.codes[at] : not_known;
        netgame::presence_mutator_set_state(field.states, at, code);
    }
    return field;
}

void presence_apply_modes(
    std::vector<ResolvedMutator>& resolved, std::optional<uint32_t> modes
) noexcept {
    std::array<netgame::PresenceClashMode, netgame::presence_mutators_max> decoded{};
    const auto count = static_cast<uint8_t>(
        resolved.size() < netgame::presence_mutators_max ? resolved.size()
                                                         : netgame::presence_mutators_max
    );
    const bool named =
        modes.has_value() && count >= 1 &&
        netgame::presence_clash_modes(*modes, count, decoded.data()) == netgame::WireError::ok;
    for (std::size_t at = 0; at < resolved.size() && at < netgame::presence_mutators_max; ++at) {
        const bool add = named && decoded[at] == netgame::PresenceClashMode::add;
        resolved[at].clashes = add ? oamut::ClashMode::add : oamut::ClashMode::replace;
    }
}

HostLoadoutBuild build_host_loadout(
    const mutator_library::Listing& listing,
    const netgame::PresenceLoadoutAssembly& assembly,
    std::optional<uint32_t> modes
) {
    constexpr uint8_t has = 0, missing = 1, other_release = 2;
    HostLoadoutBuild build;
    build.codes.assign(assembly.mutators.size(), has);
    bool all_has = true;
    for (std::size_t at = 0; at < assembly.mutators.size(); ++at) {
        const netgame::PresenceMutator& item = assembly.mutators[at];
        MutatorChoice choice;
        choice.target = item.id;
        choice.by_path = false;
        choice.options.reserve(item.options.size());
        for (const netgame::PresenceMutatorOption& option : item.options)
            choice.options.emplace_back(option.key, option.value);
        const std::optional<ResolvedMutator> found = resolve_choice(choice, listing, nullptr);
        if (!found) {
            build.codes[at] = missing;
            all_has = false;
            continue;
        }
        const bool version_differs = oamut::version_text(found->manifest.version) != item.version;
        const bool prefix_differs =
            std::memcmp(
                found->package.data(), item.sha256_prefix.data(), item.sha256_prefix.size()
            ) != 0;
        if (version_differs || prefix_differs) {
            build.codes[at] = other_release;
            all_has = false;
            continue;
        }
        build.resolved.push_back(*found);
    }
    if (!all_has)
        return build;
    presence_apply_modes(build.resolved, modes);
    build.wanted = loadout_digest(loadout_of(build.resolved));
    if (build.wanted == assembly.digest) {
        build.ok = true;
        return build;
    }
    if (!build.codes.empty())
        build.codes[0] = other_release;
    return build;
}

} // namespace oa::data::mutators
