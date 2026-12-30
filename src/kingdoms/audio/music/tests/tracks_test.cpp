// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu numbers, playback controls and the shuffled file names, without a sound device.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/audio/mixer.hpp"
#include "oa/base/rand15.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <type_traits>

namespace {

using namespace oa::kingdoms::audio::music;
using oa::kingdoms::KingdomsGame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/audio/music/tests/cases/tracks_test.txt"
};

enum CloseStreamBuffer : int8_t { close_stream_player };

struct CloseStreamCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    /// Index into close_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseStreamCalled : uint8_t { close_stream_calls_close };

inline const auto& close_stream_cases = reference_file.cases<CloseStreamCase, 2>("close_stream");
inline const auto& close_stream_changes = reference_file.changes<2>("close_stream");
inline const auto& close_stream_calls =
    reference_file.calls<CloseStreamCalled, 1, 1>("close_stream");

enum CompletionBuffer : int8_t { completion_player };

struct CompletionCase {
    const char* name{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    oa::test::Ref host_open{};
    oa::test::Ref host_start{};
    oa::test::Ref host_level{};
    oa::test::Ref host_status{};
    oa::test::Ref host_callback{};
    oa::test::Ref active{};
    /// Index into completion_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into completion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CompletionCalled : uint8_t {
    completion_calls_close,
    completion_calls_open,
    completion_calls_start,
    completion_calls_level,
    completion_calls_status,
    completion_calls_callback,
    completion_calls_variant
};

inline const auto& completion_cases = reference_file.cases<CompletionCase, 2>("completion");
inline const auto& completion_changes = reference_file.changes<4>("completion");
inline const auto& completion_calls = reference_file.calls<CompletionCalled, 3, 9>("completion");

enum InterfaceTracksBuffer : int8_t {
    interface_tracks_game,
    interface_tracks_thread,
    interface_tracks_variant_name
};

struct InterfaceTracksCase {
    const char* name{};
    oa::test::Ref match{};
    /// Index into interface_tracks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into interface_tracks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InterfaceTracksCalled : uint8_t {
    interface_tracks_calls_variant,
    interface_tracks_calls_path,
    interface_tracks_calls_open_file,
    interface_tracks_calls_section,
    interface_tracks_calls_read,
    interface_tracks_calls_thread
};

using InterfaceTracksCall = oa::test::Call<InterfaceTracksCalled, 5>;

inline const auto& interface_tracks_cases =
    reference_file.cases<InterfaceTracksCase, 6>("interface_tracks");
inline const auto& interface_tracks_changes = reference_file.changes<42>("interface_tracks");
inline const auto& interface_tracks_calls =
    reference_file.calls<InterfaceTracksCalled, 5, 70>("interface_tracks");

enum LoadTrackBuffer : int8_t { load_track_player };

struct LoadTrackCase {
    oa::test::Ref self{};
    int32_t player_loaded{};
    int32_t player_failed{};
    uint32_t active{};
    int32_t result{};
    bool active_written{};
    uint32_t active_after{};
    /// Index into load_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadTrackCalled : uint8_t { load_track_calls_variant, load_track_calls_count_files };

inline const auto& load_track_cases = reference_file.cases<LoadTrackCase, 6>("load_track");
inline const auto& load_track_changes = reference_file.changes<130>("load_track");
inline const auto& load_track_calls = reference_file.calls<LoadTrackCalled, 2, 4>("load_track");

enum OpenStreamBuffer : int8_t { open_stream_player, open_stream_file };

struct OpenStreamCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref path{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    oa::test::Ref host_open{};
    oa::test::Ref host_start{};
    oa::test::Ref host_level{};
    int32_t result{};
    /// Index into open_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenStreamCalled : uint8_t {
    open_stream_calls_close,
    open_stream_calls_open,
    open_stream_calls_start,
    open_stream_calls_level
};

inline const auto& open_stream_cases = reference_file.cases<OpenStreamCase, 5>("open_stream");
inline const auto& open_stream_changes = reference_file.changes<3>("open_stream");
inline const auto& open_stream_calls = reference_file.calls<OpenStreamCalled, 3, 10>("open_stream");

enum OpenTrackBuffer : int8_t { open_track_player, open_track_game, open_track_console };

struct OpenTrackCase {
    const char* name{};
    oa::test::Ref tokens{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref game_player{};
    oa::test::Ref host_close{};
    oa::test::Ref host_open{};
    oa::test::Ref host_start{};
    oa::test::Ref host_level{};
    oa::test::Ref match{};
    /// Index into open_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenTrackCalled : uint8_t {
    open_track_calls_close,
    open_track_calls_open,
    open_track_calls_start,
    open_track_calls_level,
    open_track_calls_number,
    open_track_calls_variant
};

inline const auto& open_track_cases = reference_file.cases<OpenTrackCase, 3>("open_track");
inline const auto& open_track_changes = reference_file.changes<3>("open_track");
inline const auto& open_track_calls = reference_file.calls<OpenTrackCalled, 3, 18>("open_track");

enum PauseStreamBuffer : int8_t { pause_stream_player, pause_stream_game };

struct PauseStreamCase {
    const char* name{};
    int32_t resume{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref game_player{};
    oa::test::Ref host_pause{};
    oa::test::Ref match{};
    /// Index into pause_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PauseStreamCalled : uint8_t { pause_stream_calls_pause };

inline const auto& pause_stream_cases = reference_file.cases<PauseStreamCase, 5>("pause_stream");
inline const auto& pause_stream_calls =
    reference_file.calls<PauseStreamCalled, 2, 4>("pause_stream");

enum PumpStreamBuffer : int8_t { pump_stream_player };

struct PumpStreamCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    oa::test::Ref host_open{};
    oa::test::Ref host_start{};
    oa::test::Ref host_level{};
    oa::test::Ref host_status{};
    oa::test::Ref host_callback{};
    /// Index into pump_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PumpStreamCalled : uint8_t {
    pump_stream_calls_close,
    pump_stream_calls_open,
    pump_stream_calls_start,
    pump_stream_calls_level,
    pump_stream_calls_status,
    pump_stream_calls_callback,
    pump_stream_calls_variant
};

inline const auto& pump_stream_cases = reference_file.cases<PumpStreamCase, 28>("pump_stream");
inline const auto& pump_stream_changes = reference_file.changes<56>("pump_stream");
inline const auto& pump_stream_calls =
    reference_file.calls<PumpStreamCalled, 3, 132>("pump_stream");

enum QueryPlayerBuffer : int8_t { query_player_player };

struct QueryPlayerCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    int32_t result{};
    /// Index into query_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into query_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QueryPlayerCalled : uint8_t { query_player_calls_variant, query_player_calls_count_files };

inline const auto& query_player_cases = reference_file.cases<QueryPlayerCase, 2>("query_player");
inline const auto& query_player_changes = reference_file.changes<2>("query_player");
inline const auto& query_player_calls =
    reference_file.calls<QueryPlayerCalled, 2, 4>("query_player");

enum SelectTrackBuffer : int8_t { select_track_player };

struct SelectTrackCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    oa::test::Ref host_open{};
    oa::test::Ref host_start{};
    oa::test::Ref host_level{};
    int32_t result{};
    /// Index into select_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectTrackCalled : uint8_t {
    select_track_calls_close,
    select_track_calls_open,
    select_track_calls_start,
    select_track_calls_level,
    select_track_calls_variant
};

inline const auto& select_track_cases = reference_file.cases<SelectTrackCase, 3>("select_track");
inline const auto& select_track_changes = reference_file.changes<3>("select_track");
inline const auto& select_track_calls =
    reference_file.calls<SelectTrackCalled, 3, 12>("select_track");

enum SetEnabledBuffer : int8_t { set_enabled_player };

struct SetEnabledCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    /// Index into set_enabled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_enabled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetEnabledCalled : uint8_t { set_enabled_calls_close };

inline const auto& set_enabled_cases = reference_file.cases<SetEnabledCase, 4>("set_enabled");
inline const auto& set_enabled_changes = reference_file.changes<12>("set_enabled");
inline const auto& set_enabled_calls = reference_file.calls<SetEnabledCalled, 1, 1>("set_enabled");

enum SetPausedBuffer : int8_t { set_paused_player };

struct SetPausedCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_pause{};
    int32_t result{};
    /// Index into set_paused_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetPausedCalled : uint8_t { set_paused_calls_pause };

inline const auto& set_paused_cases = reference_file.cases<SetPausedCase, 6>("set_paused");
inline const auto& set_paused_calls = reference_file.calls<SetPausedCalled, 2, 3>("set_paused");

enum SetVolumeBuffer : int8_t { set_volume_player };

struct SetVolumeCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_level{};
    /// Index into set_volume_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_volume_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetVolumeCalled : uint8_t { set_volume_calls_level };

inline const auto& set_volume_cases = reference_file.cases<SetVolumeCase, 3>("set_volume");
inline const auto& set_volume_changes = reference_file.changes<6>("set_volume");
inline const auto& set_volume_calls = reference_file.calls<SetVolumeCalled, 2, 2>("set_volume");

enum ShuffleBuffer : int8_t { shuffle_player, shuffle_names, shuffle_thread };

struct ShuffleCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref list{};
    uint32_t thread_seed{};
    /// Index into shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShuffleCalled : uint8_t { shuffle_calls_thread };

inline const auto& shuffle_cases = reference_file.cases<ShuffleCase, 8>("shuffle");
inline const auto& shuffle_changes = reference_file.changes<205>("shuffle");
inline const auto& shuffle_calls = reference_file.calls<ShuffleCalled, 1, 83>("shuffle");

enum ShuffleNumbersBuffer : int8_t {
    shuffle_numbers_player,
    shuffle_numbers_source,
    shuffle_numbers_thread
};

struct ShuffleNumbersCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref list{};
    uint8_t source_values[33]{};
    uint32_t thread_seed{};
    /// Index into shuffle_numbers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_numbers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShuffleNumbersCalled : uint8_t { shuffle_numbers_calls_thread };

inline const auto& shuffle_numbers_cases =
    reference_file.cases<ShuffleNumbersCase, 6>("shuffle_numbers");
inline const auto& shuffle_numbers_changes = reference_file.changes<103>("shuffle_numbers");
inline const auto& shuffle_numbers_calls =
    reference_file.calls<ShuffleNumbersCalled, 1, 69>("shuffle_numbers");

enum StopStreamBuffer : int8_t { stop_stream_player };

struct StopStreamCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_close{};
    int32_t result{};
    /// Index into stop_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StopStreamCalled : uint8_t { stop_stream_calls_close };

inline const auto& stop_stream_cases = reference_file.cases<StopStreamCase, 2>("stop_stream");
inline const auto& stop_stream_changes = reference_file.changes<2>("stop_stream");
inline const auto& stop_stream_calls = reference_file.calls<StopStreamCalled, 1, 1>("stop_stream");

enum StreamStatusBuffer : int8_t { stream_status_player };

struct StreamStatusCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    oa::test::Ref host_status{};
    int32_t result{};
    /// Index into stream_status_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StreamStatusCalled : uint8_t { stream_status_calls_status };

inline const auto& stream_status_cases = reference_file.cases<StreamStatusCase, 6>("stream_status");
inline const auto& stream_status_calls =
    reference_file.calls<StreamStatusCalled, 1, 5>("stream_status");

/// Checks each call as it happens and supplies the recorded result.
template <class Call>
struct Calls {
    std::span<const Call> pending;

    const Call& next(auto operation) {
        OA_CHECK(!pending.empty());
        if (pending.empty()) {
            static constexpr Call unexpected{};
            return unexpected;
        }
        const auto& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == operation);
        return call;
    }
};

using PlayerBytes = std::array<uint8_t, sizeof(MusicPlayer)>;

/// Gives each untouched byte a distinct value from the cleared fields.
MusicPlayer filled_player() {
    PlayerBytes bytes;
    bytes.fill(0xa5);
    return std::bit_cast<MusicPlayer>(bytes);
}

/// Identifies the host operations used in one group of recordings.
struct Operations {
    int close{-1};
    int open{-1};
    int start{-1};
    int level{-1};
    int status{-1};
    int callback{-1};
    int pause{-1};
    int number{-1};
    int variant{-1};
    int count_files{-1};
    int wave{-1};
};

/// Holds the words supplied to a device operation, including reference locations.
struct Request {
    int operation{};
    int buffer[3]{};
    uint32_t word[3]{};
    uint32_t result{};
};

/// Checks the host boundary in order while the player handles its own state.
struct Device {
    static constexpr uint32_t reference = 939528192u;
    MusicPlayer player{};
    PlaybackHooks hooks{};
    Operations ops{};
    std::vector<Request> requests;
    size_t cursor{};
    int tokens{};
    std::string opened;
    StreamCallback callback{};
    std::unique_ptr<oa::AssetStore> files;

    Request next(int operation) {
        OA_CHECK(cursor < requests.size());
        if (cursor >= requests.size())
            return {};
        auto call = requests[cursor++];
        OA_CHECK(call.operation == operation);
        return call;
    }

    /// Supplies a mounted set with the recorded number of matching files.
    void prepare_files(uint32_t count) {
        files = std::make_unique<oa::AssetStore>("music-test-empty");
        oa::MutatorLayerSpec spec;
        spec.label = "tracks";
        for (uint32_t i = 0; i <= count; ++i) {
            oa::MutatorLayerEntry entry;
            entry.path = "Music/" + std::to_string(i) + (i == count ? ".txt" : ".wav");
            entry.owner = "music";
            entry.kind = oa::MutatorSourceKind::contents;
            entry.contents = std::make_shared<const std::vector<uint8_t>>();
            spec.entries.push_back(std::move(entry));
        }
        OA_CHECK(files->mount_mutator_layer(std::move(spec)));
        files->observe_lookups({this, [](void* context, std::string_view pattern) {
                                    auto& device = *static_cast<Device*>(context);
                                    const auto call = device.next(device.ops.count_files);
                                    OA_CHECK(pattern == "Music\\*.WAV");
                                    OA_CHECK(call.word[1] == 0);
                                }});
        hooks.files = files.get();
    }

    Device(const auto& c, const auto& calls, Operations operations) : ops(operations) {
        if constexpr (requires { c.player_driver; }) {
            player.driver = c.player_driver;
            player.count = c.player_count;
            player.numbered = c.player_numbered;
            player.current = c.player_current;
            player.mode = c.player_mode;
            player.stream = c.player_stream;
            player.stream_volume = c.player_volume;
            player.music_enabled = c.player_enabled;
            player.music_state = c.player_playback;
        } else {
            player = filled_player();
            hooks.active = c.active;
        }
        player.music_started = c.player_loaded;
        player.startup_failed = c.player_failed;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            Request request{};
            request.operation = call.called;
            request.result = static_cast<uint32_t>(call.result.offset);
            for (size_t i = 0; i < call.argument_count; ++i) {
                request.buffer[i] = call.arguments[i].buffer;
                request.word[i] = static_cast<uint32_t>(call.arguments[i].offset);
            }
            if (request.operation == ops.count_files)
                prepare_files(request.result);
            requests.push_back(request);
        }
        hooks.context = this;
        hooks.resolve = [](void* context, uint32_t ref) -> MusicPlayer& {
            OA_CHECK(ref == reference);
            return static_cast<Device*>(context)->player;
        };
        hooks.token_int = [](void* context, void* source, int32_t index, int32_t fallback) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.number);
            OA_CHECK(source == &d.tokens);
            OA_CHECK(call.buffer[0] == open_track_console);
            OA_CHECK(index == static_cast<int32_t>(call.word[1]));
            OA_CHECK(fallback == static_cast<int32_t>(call.word[2]));
            return static_cast<int32_t>(call.result);
        };
        hooks.variant = [](void* context) -> const char* {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(d.next(d.ops.variant).result == 0);
            if (d.hooks.files && !d.player.music_started && d.hooks.active) {
                OA_CHECK(d.hooks.active == reference);
                OA_CHECK(d.player.mode == 2);
                OA_CHECK(d.player.current == 0);
                OA_CHECK(d.player.music_state == 0);
            }
            return nullptr;
        };
        hooks.build_path = [](void*,
                              const char* variant,
                              std::span<char> path,
                              const char* directory,
                              const char* stem,
                              const char* extension) {
            OA_CHECK(!variant);
            OA_CHECK(path.size() == 260);
            const auto file = std::string(directory) + "\\" + stem + "." + extension;
            OA_CHECK(file.size() < path.size());
            if (file.size() < path.size())
                std::memcpy(path.data(), file.c_str(), file.size() + 1);
        };
        hooks.close = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(stream == d.next(d.ops.close).word[0]);
            OA_CHECK(stream == d.player.stream);
        };
        hooks.open = [](void* context, uint32_t driver, const char* name, int32_t bytes) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.open);
            OA_CHECK(driver == call.word[0]);
            OA_CHECK(bytes == static_cast<int32_t>(call.word[2]));
            if (call.buffer[1] == pump_stream_player) {
                OA_CHECK(name == d.player.names[d.player.current]);
                OA_CHECK(call.word[1] == 736u + static_cast<uint32_t>(d.player.current) * 260u);
            }
            d.opened = name;
            return call.result;
        };
        hooks.start = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(stream == d.next(d.ops.start).word[0]);
            OA_CHECK(stream == d.player.stream);
        };
        hooks.level = [](void* context, uint32_t stream, int32_t level) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.level);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(level == static_cast<int32_t>(call.word[1]));
        };
        hooks.status = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.status);
            OA_CHECK(stream == call.word[0]);
            return static_cast<int32_t>(call.result);
        };
        hooks.on_end = [](void* context, uint32_t stream, StreamCallback finished) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.callback);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(d.player.music_state == 1);
            OA_CHECK(finished != nullptr);
            d.callback = finished;
        };
        hooks.pause = [](void* context, uint32_t stream, int32_t paused) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.pause);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(paused == static_cast<int32_t>(call.word[1]));
        };
    }
};

/// Checks the whole player, including fields that should survive the operation.
void check_player(
    const auto& cases,
    const auto& calls,
    const auto& changes,
    Operations ops,
    auto run,
    std::span<const std::string_view> paths = {}
) {
    size_t index = 0;
    for (const auto& c : cases) {
        Device device(c, calls, ops);
        if constexpr (
            std::is_same_v<std::remove_cvref_t<decltype(c)>, PumpStreamCase> ||
            std::is_same_v<std::remove_cvref_t<decltype(c)>, CompletionCase>
        ) {
            auto& p = device.player;
            p.numbers[0] = 7;
            p.numbers[1] = 255;
            p.numbers[2] = 9;
            std::memcpy(p.names[0], "abc", 4);
            std::memcpy(p.names[1], "def", 4);
            std::memcpy(p.names[2], "ghi", 4);
        }
        auto expected = std::bit_cast<PlayerBytes>(device.player);
        if constexpr (requires { c.first_change; }) {
            for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
                OA_CHECK(change.buffer == pump_stream_player);
                expected.at(change.offset) = change.value;
            }
        }
        run(device, c);
        OA_CHECK(std::bit_cast<PlayerBytes>(device.player) == expected);
        OA_CHECK(device.cursor == device.requests.size());
        if (!paths.empty()) {
            OA_CHECK(paths.size() == std::size(cases));
            OA_CHECK(device.opened == paths[index]);
        }
        ++index;
    }
}

/// Exercises both selectors, completion on the current device and the menu commands.
void check_playback() {
    StreamCallback finished{};
    check_player(
        close_stream_cases,
        close_stream_calls,
        close_stream_changes,
        {.close = close_stream_calls_close},
        [](Device& d, const auto&) { music_close_stream(d.player, d.hooks); }
    );
    check_player(
        set_enabled_cases,
        set_enabled_calls,
        set_enabled_changes,
        {.close = set_enabled_calls_close},
        [](Device& d, const auto& c) { music_set_enabled(d.player, c.value, d.hooks); }
    );
    check_player(
        set_paused_cases,
        set_paused_calls,
        nullptr,
        {.pause = set_paused_calls_pause},
        [](Device& d, const auto& c) {
            OA_CHECK(music_set_paused(d.player, c.value, d.hooks) == c.result);
        }
    );
    check_player(
        set_volume_cases,
        set_volume_calls,
        set_volume_changes,
        {.level = set_volume_calls_level},
        [](Device& d, const auto& c) { music_set_volume(d.player, c.value, d.hooks); }
    );
    check_player(
        stream_status_cases,
        stream_status_calls,
        nullptr,
        {.status = stream_status_calls_status},
        [](Device& d, const auto& c) {
            OA_CHECK(music_stream_status(d.player, d.hooks) == c.result);
        }
    );
    check_player(
        stop_stream_cases,
        stop_stream_calls,
        stop_stream_changes,
        {.close = stop_stream_calls_close},
        [](Device& d, const auto& c) { OA_CHECK(music_stop_stream(d.player, d.hooks) == c.result); }
    );
    check_player(
        query_player_cases,
        query_player_calls,
        query_player_changes,
        {.variant = query_player_calls_variant, .count_files = query_player_calls_count_files},
        [](Device& d, const auto& c) {
            OA_CHECK(music_query_player(d.player, d.hooks) == c.result);
        }
    );
    constexpr std::string_view open_stream_paths[] = {
        "", "theme.wav", "theme.wav", "theme.wav", "theme.wav"
    };
    check_player(
        open_stream_cases,
        open_stream_calls,
        open_stream_changes,
        {.close = open_stream_calls_close,
         .open = open_stream_calls_open,
         .start = open_stream_calls_start,
         .level = open_stream_calls_level},
        [](Device& d, const auto& c) {
            OA_CHECK(music_open_stream(d.player, "theme.wav", d.hooks) == c.result);
        },
        open_stream_paths
    );
    constexpr std::string_view select_track_paths[] = {
        "Music\\Track1.WAV", "Music\\Track-312.WAV", "Music\\Track0.WAV"
    };
    check_player(
        select_track_cases,
        select_track_calls,
        select_track_changes,
        {.close = select_track_calls_close,
         .open = select_track_calls_open,
         .start = select_track_calls_start,
         .level = select_track_calls_level,
         .variant = select_track_calls_variant},
        [](Device& d, const auto& c) {
            OA_CHECK(music_select_track(d.player, c.value, d.hooks) == c.result);
        },
        select_track_paths
    );
    check_player(
        load_track_cases,
        load_track_calls,
        load_track_changes,
        {.variant = load_track_calls_variant, .count_files = load_track_calls_count_files},
        [](Device& d, const auto& c) {
            OA_CHECK(music_load_track(d.player, Device::reference, d.hooks) == c.result);
            OA_CHECK(d.hooks.active == (c.active_written ? c.active_after : c.active));
        }
    );
    constexpr std::string_view open_track_paths[] = {
        "Music\\Track0.WAV", "Music\\Track271.WAV", "Music\\Track-2.WAV"
    };
    check_player(
        open_track_cases,
        open_track_calls,
        open_track_changes,
        {.close = open_track_calls_close,
         .open = open_track_calls_open,
         .start = open_track_calls_start,
         .level = open_track_calls_level,
         .number = open_track_calls_number,
         .variant = open_track_calls_variant},
        [](Device& d, const auto&) {
            auto game = std::make_unique<KingdomsGame>();
            game->mission_object = Device::reference;
            music_open_track(*game, &d.tokens, d.hooks);
        },
        open_track_paths
    );
    check_player(
        pause_stream_cases,
        pause_stream_calls,
        nullptr,
        {.pause = pause_stream_calls_pause},
        [](Device& d, const auto& c) {
            auto game = std::make_unique<KingdomsGame>();
            game->mission_object =
                c.game_player.buffer == pause_stream_player ? Device::reference : 0;
            music_pause_stream(*game, c.resume, d.hooks);
        }
    );
    constexpr std::string_view pump_stream_paths[] = {
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "Music\\Track1.WAV",
        "Music\\Track1.WAV",
        "Music\\Track2.WAV",
        "Music\\Track3.WAV",
        "Music\\Track4.WAV",
        "Music\\Track-2147483648.WAV",
        "Music\\Track1.WAV",
        "Music\\Track255.WAV",
        "Music\\Track7.WAV",
        "Music\\Track7.WAV",
        "def",
        "ghi",
        "abc",
        "abc",
        "",
        "def",
        "",
        "def",
        "abc"
    };
    check_player(
        pump_stream_cases,
        pump_stream_calls,
        pump_stream_changes,
        {.close = pump_stream_calls_close,
         .open = pump_stream_calls_open,
         .start = pump_stream_calls_start,
         .level = pump_stream_calls_level,
         .status = pump_stream_calls_status,
         .callback = pump_stream_calls_callback,
         .variant = pump_stream_calls_variant},
        [&](Device& d, const auto&) {
            music_pump_stream(d.player, d.hooks);
            if (d.callback)
                finished = d.callback;
        },
        pump_stream_paths
    );
    constexpr std::string_view completion_paths[] = {"def", ""};
    check_player(
        completion_cases,
        completion_calls,
        completion_changes,
        {.close = completion_calls_close,
         .open = completion_calls_open,
         .start = completion_calls_start,
         .level = completion_calls_level,
         .status = completion_calls_status,
         .callback = completion_calls_callback,
         .variant = completion_calls_variant},
        [&](Device& d, const auto& c) {
            OA_CHECK(finished != nullptr);
            d.hooks.active = Device::reference;
            if (finished)
                finished(d.hooks, static_cast<uint32_t>(c.value));
        },
        completion_paths
    );
}

/// Supplies a real definition to the archive reader for each menu case.
std::string menu_text(std::string_view name) {
    if (name == "missing file")
        return {};
    if (name == "missing section")
        return "[Other]{musictracks=8;}";
    if (name == "empty")
        return "[InterfaceMusic]{}";
    if (name == "same byte")
        return "[InterfaceMusic]{musictracks=165;}";
    if (name == "numbers")
        return "[InterfaceMusic]{musictracks=15, 2  +257\t-1\n0 09x,4;}";
    OA_CHECK(name == "last slot");
    return "[InterfaceMusic]{musictracks=1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,"
           "17,18,19,20,21,22,23,24,25,26,27,28,29,30,31;}";
}

/// Checks the path, missing definitions, number conversion and untouched tail.
void check_menu() {
    struct Archive : Calls<InterfaceTracksCall> {
        std::string text;
        bool closed{};
    };

    for (const auto& c : interface_tracks_cases) {
        // Only variant, path and archive open cross this boundary. The reader's
        // internal token calls are recorded separately from the playlist bytes.
        constexpr size_t archive_calls = 3;
        Archive archive{
            {std::span(interface_tracks_calls).subspan(c.first_call, archive_calls)},
            menu_text(c.name)
        };
        InterfaceHooks hooks{};
        hooks.context = &archive;
        hooks.variant = [](void* context) -> const char* {
            const auto& call = static_cast<Archive*>(context)->next(interface_tracks_calls_variant);
            return call.result.buffer == interface_tracks_variant_name ? "mod" : nullptr;
        };
        hooks.build_path = [](void* context,
                              const char* variant,
                              std::span<char> path,
                              const char* directory,
                              const char* stem,
                              const char* extension) {
            const auto& call = static_cast<Archive*>(context)->next(interface_tracks_calls_path);
            OA_CHECK(
                (variant != nullptr) == (call.arguments[0].buffer == interface_tracks_variant_name)
            );
            if (variant)
                OA_CHECK(std::string_view(variant) == "mod");
            OA_CHECK(path.size() == 256);
            OA_CHECK(std::string_view(directory) == "gamedata");
            OA_CHECK(std::string_view(stem) == "interface");
            OA_CHECK(std::string_view(extension) == "TDF");
            const std::string file =
                variant ? "gamedata/mod/interface.TDF" : "gamedata/interface.TDF";
            std::memcpy(path.data(), file.c_str(), file.size() + 1);
        };
        hooks.file.context = &archive;
        hooks.file.open_loose = [](void*, const char*) -> void* {
            OA_CHECK(false);
            return nullptr;
        };
        hooks.file.open_archived = [](void* context, const char* path) -> void* {
            auto& state = *static_cast<Archive*>(context);
            const auto& call = state.next(interface_tracks_calls_open_file);
            OA_CHECK(call.arguments[2].offset == 0);
            OA_CHECK(
                std::string_view(path) == (state.text.starts_with("[Other]")
                                               ? "gamedata/mod/interface.TDF"
                                               : "gamedata/interface.TDF")
            );
            return call.result.offset ? context : nullptr;
        };
        hooks.file.file_size = [](void* context, void*) {
            return static_cast<int32_t>(static_cast<Archive*>(context)->text.size());
        };
        hooks.file.seek = [](void*, void*, int32_t position) { OA_CHECK(position == 0); };
        hooks.file.read = [](void* context, void*, void* bytes, int32_t size) {
            const auto& text = static_cast<Archive*>(context)->text;
            OA_CHECK(static_cast<size_t>(size) == text.size());
            std::memcpy(bytes, text.data(), text.size());
            return size;
        };
        hooks.file.file_flag = [](void*, void*) { return 0; };
        hooks.file.close = [](void* context, void*) {
            static_cast<Archive*>(context)->closed = true;
        };
        std::array<uint8_t, 32> tracks;
        tracks.fill(0xa5);
        auto expected = tracks;
        constexpr size_t menu_begin = 85864;
        for (const auto& change :
             std::span(interface_tracks_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == interface_tracks_game);
            expected.at(change.offset - menu_begin) = change.value;
        }
        music_load_interface_tracks(tracks, hooks);
        OA_CHECK(tracks == expected);
        OA_CHECK(archive.closed == !archive.text.empty());
        OA_CHECK(archive.pending.empty());
    }
}

/// Rebuilds the input slots including a gap and the last occupied slot.
void fill_names(KingdomsGame& game, std::string_view name) {
    auto& list = game.music_track;
    if (name == "empty")
        return;
    if (name == "one") {
        std::memcpy(list[0], "solo", 5);
        std::memcpy(list[2], "unused", 7);
    } else if (name == "retry") {
        std::memcpy(list[0], "one", 4);
        std::memcpy(list[1], "two", 4);
        std::memcpy(list[2], "three", 6);
        std::memcpy(list[3], "four", 5);
    } else if (name == "full" || name == "seventh") {
        const int count = name == "full" ? 32 : 7;
        for (int i = 0; i < count; ++i)
            list[i][0] = static_cast<char>('A' + i);
    } else if (name == "single character") {
        list[0][0] = 'a';
        list[2][0] = 'p';
    } else {
        OA_CHECK(name == "midpoint" || name == "maximum");
        list[0][0] = 'X';
        list[1][0] = 'Y';
    }
}

/// Checks every playlist byte and the final seed, including discarded draws.
void check_shuffle(
    const auto& cases,
    const auto& changes,
    const auto& calls,
    int player_buffer,
    int thread_buffer,
    int draw,
    auto run
) {
    for (const auto& c : cases) {
        auto player = filled_player();
        auto expected = std::bit_cast<PlayerBytes>(player);
        auto seed = c.thread_seed;
        auto expected_seed = std::bit_cast<std::array<uint8_t, 4>>(seed);
        for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == player_buffer) {
                expected.at(change.offset) = change.value;
            } else {
                OA_CHECK(change.buffer == thread_buffer);
                constexpr size_t seed_begin = 20;
                expected_seed.at(change.offset - seed_begin) = change.value;
            }
        }
        run(player, c, seed);
        OA_CHECK(std::bit_cast<PlayerBytes>(player) == expected);
        OA_CHECK(seed == std::bit_cast<uint32_t>(expected_seed));
        auto advanced = c.thread_seed;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.called == draw);
            OA_CHECK(call.result.buffer == thread_buffer);
            (void)oa::base::rand15::rand15_step(&advanced);
        }
        OA_CHECK(seed == advanced);
    }
}

/// Checks both playlist formats, including the different empty and full cases.
void check_lists() {
    check_shuffle(
        shuffle_cases,
        shuffle_changes,
        shuffle_calls,
        shuffle_player,
        shuffle_thread,
        shuffle_calls_thread,
        [](MusicPlayer& player, const auto& c, uint32_t& seed) {
            auto game = std::make_unique<KingdomsGame>();
            fill_names(*game, c.name);
            music_shuffle_track_list(player, *game, seed);
        }
    );
    check_shuffle(
        shuffle_numbers_cases,
        shuffle_numbers_changes,
        shuffle_numbers_calls,
        shuffle_numbers_player,
        shuffle_numbers_thread,
        shuffle_numbers_calls_thread,
        [](MusicPlayer& player, const auto& c, uint32_t& seed) {
            music_shuffle_numbers(
                player, c.list.buffer == shuffle_numbers_source ? c.source_values : nullptr, seed
            );
        }
    );
}

} // namespace

int main() {
    check_playback();
    check_lists();
    check_menu();
    auto game = std::make_unique<KingdomsGame>();
    game->mission_object = 1;
    oa::test::expect_abort_with("resolve music player", [&] { music_pause_stream(*game, 0, {}); });
    oa::test::expect_abort_with("pause_stream", [] {
        MusicPlayer player{};
        player.music_enabled = 1;
        player.stream = 8;
        player.music_state = 1;
        music_set_paused(player, 1, {});
    });
    oa::test::expect_abort_with("music playlist index", [] {
        MusicPlayer player{};
        player.mode = 2;
        player.current = 31;
        player.count = 33;
        player.music_state = 1;
        music_pump_stream(player, {});
    });
    oa::test::expect_abort_with("unterminated music track name", [] {
        MusicPlayer player{};
        player.mode = 2;
        player.count = 1;
        player.music_state = 1;
        std::memset(player.names[0], 'y', 260);
        music_pump_stream(player, {});
    });
    oa::test::expect_abort_with("unterminated music track name", [&] {
        std::memset(game->music_track[0], 'z', 260);
        MusicPlayer player{};
        uint32_t seed = 1;
        music_shuffle_track_list(player, *game, seed);
    });
    return oa::test::check_exit_status();
}
