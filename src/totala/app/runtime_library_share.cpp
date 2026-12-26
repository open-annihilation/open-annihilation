// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation shares an archive even when the player has a raw
// recording. The Library's shared worker sends it and keeps the session.

#include "library_host.hpp"

#include "oa/app/shell/user_folder.hpp"
#include "oa/data/replays/interface_words.hpp"
#include "oa/data/replays/long_replay.hpp"
#include "oa/formats/oademo/oademo.hpp"
#include "oa/formats/oademo/recording_walk.hpp"
#include "oa/formats/tad.hpp"
#include "oa/ui/replay_shelf/share.hpp"

#include <algorithm>
#include <filesystem>
#include <span>
#include <utility>
#include <vector>

namespace oa::app {
namespace fs = std::filesystem;
namespace library = oa::ui::library;
namespace oademo = oa::formats::oademo;
namespace replay_data = oa::data::replays;
namespace replay_shelf = oa::ui::replay_shelf;
namespace tad = oa::formats::tad;

/// Wraps a raw `.tad` the way Export does: the engine line, the mod and the content note.
///
/// @param bytes the `.tad`
/// @param file the recording, so the note beside it can be read
/// @param user_folder the player's folder, parent of Recordings
/// @return the `.oademo`, or the sentence when it cannot be written
oademo::WriteResult
wrap_shared_tad(std::span<const uint8_t> bytes, const fs::path& file, const fs::path& user_folder);

namespace {

/// Checks that exporting kept every packet and stripped player addresses.
bool packets_match(std::span<const uint8_t> source, std::span<const uint8_t> exported_archive) {
    const oademo::ReadResult exported = oademo::read(exported_archive);
    if (!exported.ok())
        return false;
    const tad::ParseResult from_export = tad::parse(exported.replay->recording);
    const tad::ParseResult from_source = tad::parse(source);
    if (!from_export.ok() || !from_source.ok())
        return false;
    if (tad::find_sector(*from_export.demo, tad::SectorType::player_address) != nullptr)
        return false;
    return from_export.demo->packets.size() == from_source.demo->packets.size();
}

/// A replay written into memory at offsets, as a share's upload holds it.
struct HeldArchive {
    std::vector<uint8_t> bytes{};
};

/// Writes the archive as the recording is read.
bool write_held(void* context, uint64_t offset, std::span<const uint8_t> bytes) {
    auto& held = *static_cast<HeldArchive*>(context);
    if (offset > held.bytes.size() || bytes.size() > held.bytes.max_size() - offset)
        return false;
    const auto at = static_cast<std::size_t>(offset);
    if (held.bytes.size() < at + bytes.size())
        held.bytes.resize(at + bytes.size());
    std::copy(bytes.begin(), bytes.end(), held.bytes.begin() + static_cast<std::ptrdiff_t>(at));
    return true;
}

/// Exports a replay whose recording is too long to read whole, for a share:
/// its own frame kept when its recording is plain and holds no address, its
/// own timeline kept (replay_data::export_long_replay).
///
/// @param file the replay
/// @param recordings the Recordings folder, for the scratch frame
/// @return the archive, or the sentence when it cannot be written
oademo::WriteResult export_long_share(const fs::path& file, const fs::path& recordings) {
    HeldArchive held;
    oademo::WriteResult exported;
    const fs::path frame =
        recordings / std::string(replay_data::replays_folder_name) / "share.frame";
    exported.error = replay_data::export_long_replay(
        file, std::nullopt, frame, oademo::ArchiveOutput{&held, write_held}
    );
    if (exported.error.empty())
        exported.bytes = std::move(held.bytes);
    return exported;
}

/// Counts a recording's packets and tells whether it holds an address, a piece at a time.
///
/// @param walk an opened walk
/// @param[out] packets the packets
/// @return false when it stopped before its end
bool count_packets(oademo::RecordingWalk& walk, uint64_t& packets) {
    tad::Packet packet;
    for (;;) {
        bool ended = false;
        if (!walk.next(packet, ended))
            return false;
        if (ended)
            break;
    }
    packets = walk.packets();
    return true;
}

/// As packets_match, for a replay whose recording is too long to read whole:
/// both recordings walked a piece at a time.
///
/// @param file the replay shared
/// @param exported_archive its export
/// @return true when the export holds no address and as many packets
bool long_packets_match(const fs::path& file, std::span<const uint8_t> exported_archive) {
    replay_data::ReplayFile source;
    oademo::RecordingWalk from_source;
    uint64_t source_packets = 0;
    if (!source.open(file) || !from_source.open_replay(source.archive()) ||
        !count_packets(from_source, source_packets))
        return false;

    struct Held {
        std::span<const uint8_t> bytes{};
    } held{exported_archive};

    const oademo::ArchiveSource exported{
        &held,
        [](void* context, uint64_t offset, std::span<uint8_t> into) {
            const auto& bytes = static_cast<const Held*>(context)->bytes;
            if (offset > bytes.size() || into.size() > bytes.size() - offset)
                return false;
            std::copy_n(
                bytes.begin() + static_cast<std::ptrdiff_t>(offset), into.size(), into.begin()
            );
            return true;
        },
        exported_archive.size()
    };
    oademo::RecordingWalk from_export;
    uint64_t exported_packets = 0;
    if (!from_export.open_replay(exported) ||
        tad::find_sector(from_export.head(), tad::SectorType::player_address) != nullptr ||
        !count_packets(from_export, exported_packets))
        return false;
    return exported_packets == source_packets;
}

/// Prepares and checks the archive the shared worker will send.
replay_shelf::ShareFile share_archive(
    const fs::path& file, const fs::path& recordings, std::span<const uint8_t> bytes, uint64_t limit
) {
    oademo::WriteResult exported;
    std::vector<uint8_t> recording;
    if (bytes.empty()) {
        exported = export_long_share(file, recordings);
    } else if (oademo::recognised(bytes)) {
        const oademo::ReadResult read = oademo::read(bytes);
        if (!read.ok())
            return {{}, std::string(replay_data::file_unreadable)};
        recording = read.replay->recording;
        exported = oademo::export_replay(*read.replay);
    } else {
        exported = wrap_shared_tad(bytes, file, recordings.parent_path());
    }
    if (!exported.ok())
        return {
            {},
            exported.error.empty() ? std::string(replay_data::file_unreadable)
                                   : std::move(exported.error)
        };
    if (exported.bytes.size() > limit)
        return {{}, std::string(replay_data::replay_larger_than_the_limit)};
    const std::span<const uint8_t> source = recording.empty() ? bytes : recording;
    if (bytes.empty() ? !long_packets_match(file, exported.bytes)
                      : !packets_match(source, exported.bytes))
        return {{}, std::string(replay_data::file_unreadable)};
    return {std::move(exported.bytes), {}};
}

} // namespace

std::string Runtime::LibraryHost::signed_handle() const {
    return sharing.signed_handle();
}

void Runtime::LibraryHost::set_share_byte_limit(uint64_t bytes) {
    sharing.byte_limit = bytes;
}

void Runtime::LibraryHost::publish_account(library::ReplayInputs& inputs) {
    sharing.publish_account(inputs);
}

void Runtime::LibraryHost::pump_core_share(Runtime&) {
    sharing.pump_core_share(screen);
}

bool Runtime::LibraryHost::take_share_action(
    Runtime& runtime, const library::ScreenResult& result
) {
    const replay_shelf::ShareSource source{
        replay_data::ReplayGame::totala,
        runtime.options_.core_prime_api,
        runtime.user_folder_ / std::string(recordings_folder_name),
        nullptr,
        share_archive
    };
    const std::string id = sharing.take_share_action(screen, result, source);
    if (!id.empty())
        open_core_replay(runtime, id);
    return false;
}

} // namespace oa::app
