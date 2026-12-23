// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bytes a Total Annihilation battle room's machines say of the host's
// mutator list: the host's whole list, a guest without one of its packages,
// and a guest that has only part of it. The Kingdoms room's bytes are pinned
// from its own rooms, in the application's lan_room_test.cpp. A field the
// record refuses is sent shorter by one game and left out by the other.

#include "oa/netgame/room_loadout/room_loadout.hpp"

#include "oa/netgame/transport/presence_codec.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace mutators = oa::data::mutators;
namespace oamut = oa::formats::oamut;
namespace wire = oa::netgame;

/// The host's record: built, both mutators, "boost" on, and Add for the first.
constexpr std::string_view whole_list_bytes =
    "f09200015084000108ebe09f365059d041fb3c8ed808f8d119cfc508194bcb2296"
    "e3401236019ac82222222222222222222222222222222222222222222222222222"
    "222222222222ff020200000000000000000a72696467652d7061636503312e32a1"
    "a1a1a1a1a1a1a10105626f6f737404747275650972696467652d6b69740133b2b2"
    "b2b2b2b2b2b20052040001000000";

/// A guest's record: lacking, position 1 named and marked not installed.
constexpr std::string_view missing_package_bytes =
    "f0530001504c000208ebe09f365059d041fb3c8ed808f8d119cfc508194bcb2296"
    "e3401236019ac80000000000000000000000000000000000000000000000000000"
    "0000000000000102020400000000000000";

/// A guest's record: one of two mutators held, and neither known yet.
constexpr std::string_view partial_list_bytes =
    "f0530001504c000008ebe09f365059d041fb3c8ed808f8d119cfc508194bcb2296"
    "e3401236019ac80000000000000000000000000000000000000000000000000000"
    "000000000000ff02010f00000000000000";

/// The record's bytes as hex digits, or empty when it does not encode.
std::string record_hex(const wire::PresenceRecord& record) {
    std::array<uint8_t, wire::presence_record_max_bytes> bytes{};
    std::size_t written = 0;
    if (wire::encode_presence(record, bytes.data(), bytes.size(), &written) != wire::WireError::ok)
        return {};
    std::string digits;
    for (std::size_t at = 0; at < written; ++at) {
        digits += "0123456789abcdef"[bytes[at] >> 4];
        digits += "0123456789abcdef"[bytes[at] & 15];
    }
    return digits;
}

/// Tells whether a record has the bytes expected, and prints the ones it has when not.
bool same_bytes(const char* what, const std::string& written, std::string_view expected) {
    if (written == expected)
        return true;
    std::fprintf(stderr, "%s: %s\n", what, written.c_str());
    return false;
}

/// A mutator with a toggle away from its default and one left on it. It
/// names no clash mode, so the machine's default decides.
mutators::ResolvedMutator ridge_pace() {
    mutators::ResolvedMutator one;
    one.manifest.id = "ridge-pace";
    one.manifest.version = *oamut::parse_version("1.2");
    for (const char* id : {"boost", "calm"}) {
        oamut::Option option;
        option.id = id;
        one.manifest.options.push_back(option);
        one.options.push_back(mutators::default_option(option));
    }
    one.options[0].toggle = true;
    one.package.fill(0xa1);
    return one;
}

/// A mutator without options that the player set to Replace.
mutators::ResolvedMutator ridge_kit() {
    mutators::ResolvedMutator one;
    one.manifest.id = "ridge-kit";
    one.manifest.version = *oamut::parse_version("3");
    one.package.fill(0xb2);
    one.clashes = oamut::ClashMode::replace;
    return one;
}

/// The list the room's host plays.
std::vector<mutators::ResolvedMutator> room_list() {
    return {ridge_pace(), ridge_kit()};
}

/// What a guest says of the room's list, before its phase and codes.
mutators::RoomListState guest_state(mutators::RoomMutatorPhase phase) {
    wire::PresenceMutators listed;
    OA_CHECK(mutators::presence_host_field(listed, room_list(), oamut::ClashMode::add) == 1);
    mutators::RoomListState state{
        .phase = phase, .digest = listed.digest, .total = listed.total, .held = listed.held
    };
    // The room keeps a mutator digest in every phase; only a built list sends it.
    state.folded.fill(0x22);
    return state;
}

/// The host sends its whole list, the options off their defaults and each clash mode.
void the_host_sends_its_whole_list() {
    wire::PresenceMutators listed;
    const uint32_t modes =
        mutators::presence_host_field(listed, room_list(), oamut::ClashMode::add);
    auto state = guest_state(mutators::RoomMutatorPhase::built);
    const std::vector<uint8_t> codes(state.total, 0);
    state.codes = codes;
    wire::PresenceRecord record;
    record.mutators = mutators::presence_state_field(state, mutators::PartialList::unknown);
    OA_CHECK(record.mutators.has_value());
    if (record.mutators)
        record.mutators->mutators = listed.mutators;
    record.mutator_modes = modes;
    OA_CHECK(same_bytes("whole list", record_hex(record), whole_list_bytes));
    // The mode of a mutator that names none is the machine's default.
    OA_CHECK(mutators::presence_host_field(listed, room_list(), oamut::ClashMode::replace) == 0);
}

/// A guest without the second package names it and every package it has.
void a_guest_names_the_missing_package() {
    const std::vector<uint8_t> codes{0, 1};
    auto state = guest_state(mutators::RoomMutatorPhase::lacking);
    state.index = 1;
    state.codes = codes;
    wire::PresenceRecord record;
    record.mutators = mutators::presence_state_field(state, mutators::PartialList::unknown);
    OA_CHECK(same_bytes("missing package", record_hex(record), missing_package_bytes));
}

/// A guest with part of the list says that it knows of no package yet.
void a_guest_with_part_of_the_list_waits() {
    auto state = guest_state(mutators::RoomMutatorPhase::receiving);
    state.held = 1;
    wire::PresenceRecord record;
    record.mutators = mutators::presence_state_field(state, mutators::PartialList::unknown);
    OA_CHECK(same_bytes("partial list", record_hex(record), partial_list_bytes));
}

/// A room without mutators sends no field, nor does a count the record refuses.
void no_list_sends_no_field() {
    constexpr auto unknown = mutators::PartialList::unknown;
    auto state = guest_state(mutators::RoomMutatorPhase::none);
    OA_CHECK(!mutators::presence_state_field(state, unknown));
    state.phase = mutators::RoomMutatorPhase::failed;
    OA_CHECK(mutators::presence_state_field(state, unknown).has_value());
    state.held = 3;
    OA_CHECK(!mutators::presence_state_field(state, unknown));
    state.total = 33;
    OA_CHECK(!mutators::presence_state_field(state, unknown));
    state.total = state.held = 0;
    OA_CHECK(!mutators::presence_state_field(state, unknown));
}

/// A mod whose version is too long goes without it, or not at all, as the caller asks.
void a_refused_version_is_the_callers_choice() {
    using mutators::FieldKept;
    using mutators::OversizedField;
    const wire::PresenceMod mod{"a-mod", "A Mod", std::string(33, '1'), 7};
    const auto no_version = [](wire::PresenceMod& refused) { refused.version.clear(); };
    const auto keep = [](wire::PresenceRecord& record,
                         const wire::PresenceMod& value,
                         void (*shorten)(wire::PresenceMod&)) {
        return mutators::presence_keep_field(
            record, &wire::PresenceRecord::mod, value, OversizedField::accepted, shorten
        );
    };
    wire::PresenceRecord record;
    OA_CHECK(keep(record, mod, nullptr) == FieldKept::left_out);
    OA_CHECK(record == wire::PresenceRecord{});
    OA_CHECK(keep(record, mod, no_version) == FieldKept::shortened);
    OA_CHECK((record.mod == wire::PresenceMod{"a-mod", "A Mod", "", 7}));
    const wire::PresenceMod whole{"a-mod", "A Mod", "1.0", 7};
    OA_CHECK(keep(record, whole, no_version) == FieldKept::whole);
    OA_CHECK(record.mod == whole);
    // What was there stays when the new value is refused even without its version.
    OA_CHECK(keep(record, {"Not An Id", "A Mod", "1.0", 7}, no_version) == FieldKept::left_out);
    OA_CHECK(record.mod == whole);
}

/// A field too large for a record is kept or refused, as the caller asks.
void a_field_past_the_records_size_is_the_callers_choice() {
    using mutators::FieldKept;
    using mutators::OversizedField;
    wire::PresenceMutatorPart part;
    part.mutators.resize(32);
    for (auto& one : part.mutators)
        one.id = std::string(64, 'a');
    wire::PresenceRecord record;
    constexpr auto field = &wire::PresenceRecord::mutator_part;
    OA_CHECK(
        mutators::presence_keep_field(record, field, part, OversizedField::refused) ==
        FieldKept::left_out
    );
    OA_CHECK(!record.mutator_part);
    OA_CHECK(
        mutators::presence_keep_field(record, field, part, OversizedField::accepted) ==
        FieldKept::whole
    );
    OA_CHECK(record.mutator_part == part);
}

/// Clash modes are kept only beside a list, and only for the mutators it names.
void clash_modes_need_their_list() {
    using mutators::FieldKept;
    const auto keep = [](wire::PresenceRecord& record, uint32_t modes) {
        return mutators::presence_keep_field(
            record, &wire::PresenceRecord::mutator_modes, modes, mutators::OversizedField::accepted
        );
    };
    wire::PresenceRecord record;
    OA_CHECK(keep(record, 1) == FieldKept::left_out);
    static_cast<void>(
        mutators::presence_host_field(record.mutators.emplace(), room_list(), oamut::ClashMode::add)
    );
    OA_CHECK(keep(record, 4) == FieldKept::left_out);
    OA_CHECK(!record.mutator_modes);
    OA_CHECK(keep(record, 3) == FieldKept::whole);
    OA_CHECK(record.mutator_modes == 3u);
}

} // namespace

int main() {
    the_host_sends_its_whole_list();
    a_guest_names_the_missing_package();
    a_guest_with_part_of_the_list_waits();
    no_list_sends_no_field();
    a_refused_version_is_the_callers_choice();
    a_field_past_the_records_size_is_the_callers_choice();
    clash_modes_need_their_list();
    return oa::test::check_exit_status();
}
