// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/audio/mixer.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace {

/// Observe the actual waves and copies at the mixer boundary on the game thread.
struct Requests {
    oa::audio::AudioFiles files{};
    oa::audio::AudioSink sink{};
    std::string loading{};
    std::map<oa::audio::BufferHandle, std::string> paths{};

    struct Request {
        std::string file;
        oa::audio::BufferHandle copy{};
        int32_t level{};
        int32_t pan{};
    };

    std::vector<Request> requests{};

    /// Keep the device context and forward every request to the real sink.
    void listen(oa::audio::Mixer& mixer) {
        static Requests* active{};
        active = this;
        files = mixer.files;
        sink = mixer.sink;
        mixer.files.load = [](void* p, const char* file, std::vector<uint8_t>* bytes) {
            active->loading = file;
            return active->files.load(p, file, bytes);
        };
        mixer.sink.create_buffer =
            [](void* p, oa::audio::BufferKind kind, oa::audio::PcmFormat format, uint32_t bytes) {
                const auto buffer = active->sink.create_buffer(p, kind, format, bytes);
                active->paths[buffer] = active->loading;
                return buffer;
            };
        mixer.sink.duplicate_buffer = [](void* p, oa::audio::BufferHandle source) {
            const auto copy = active->sink.duplicate_buffer(p, source);
            active->paths[copy] = active->paths.at(source);
            return copy;
        };
        mixer.sink.set_levels =
            [](void* p, oa::audio::BufferHandle copy, int32_t level, int32_t pan) {
                const auto& name = active->paths.at(copy);
                std::printf("Wave %s level %d pan %d\n", name.c_str(), level, pan);
                active->requests.push_back({name, copy, level, pan});
                return active->sink.set_levels(p, copy, level, pan);
            };
    }

    /// Require a new start with both the requested levels and the correct occupied voice.
    void check(
        const oa::audio::Mixer& mixer,
        const char* file,
        int64_t level,
        int64_t priority,
        int64_t pan = 64,
        bool repeat = false
    ) {
        bool found = false;
        for (const auto& request : requests) {
            if (request.file != file || request.level != level || request.pan != pan)
                continue;
            for (const auto& voice : mixer.voices)
                if (voice.buffer == request.copy && voice.priority == priority &&
                    (voice.repeating != 0) == repeat)
                    found = true;
        }
        OA_CHECK(found);
        requests.clear();
    }
};

} // namespace
