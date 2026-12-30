// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Windows installer as a source of game files (content_copy.hpp). Unless
// the caller says otherwise, the installer is recognised by its size and
// SHA-256. Its installed files are then listed and one named file is streamed
// into the copy. The installer is only read: nothing in it is run, and its
// bytes are not written out beside the copy.

#include "oa/app/game_files/content_copy.hpp"
#include "copy_steps.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles/file_names.hpp"
#include "oa/formats/inno_setup/installer.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {

using namespace copy_steps;

namespace {

namespace bundles = oa::data::content_bundles;
namespace fs = std::filesystem;
namespace inno = oa::formats::inno_setup;

constexpr std::string_view k_unrecognised = "This installer is not recognised.";
constexpr std::string_view k_unreadable = "This installer could not be read.";

/// Bytes of one installed file, compared with a copy already on disk and then
/// appended. A checksum failure never reaches this: the reader checks a piece
/// before it calls back.
struct Sink {
    const StreamRequest* request{};
    uint64_t prefix{};
    uint64_t compared{};
    uint64_t written{};
    bool mismatch{};
    bool stopped{};
    bool no_space{};
    bool failed{};
    std::string problem;
    oa::base::sha256::Hasher hasher{};
    OwnedFile existing{};
    OwnedFile destination{};
};

bool take_bytes(void* context, std::span<const uint8_t> bytes) {
    auto* sink = static_cast<Sink*>(context);
    size_t at = 0;
    while (at < bytes.size() && sink->compared < sink->prefix) {
        uint8_t held[4096];
        const uint64_t room = std::min<uint64_t>(sizeof held, bytes.size() - at);
        const uint64_t step = std::min<uint64_t>(room, sink->prefix - sink->compared);
        const size_t want = static_cast<size_t>(step);
        const size_t got = std::fread(held, 1, want, sink->existing.get());
        if (std::ferror(sink->existing.get()) != 0) {
            sink->failed = true;
            sink->problem = "the copy could not be read";
            return false;
        }
        if (got != want || !std::equal(held, held + got, bytes.data() + at)) {
            sink->mismatch = true;
            return false;
        }
        oa::base::sha256::update(sink->hasher, std::span<const uint8_t>(bytes.data() + at, got));
        sink->compared += got;
        at += got;
    }
    if (at == bytes.size())
        return true;
    if (stopped_now(sink->request->stop)) {
        sink->stopped = true;
        return false;
    }
    if (!sink->destination) {
        const char* mode = sink->prefix == 0 ? "wb" : "ab";
        sink->destination.reset(oa::platform::open_file(sink->request->destination, mode));
        if (!sink->destination) {
            sink->failed = true;
            sink->problem = "the copy could not be written";
            return false;
        }
    }
    const size_t want = bytes.size() - at;
    errno = 0;
    const size_t put = std::fwrite(bytes.data() + at, 1, want, sink->destination.get());
    if (put != want) {
        if (disk_is_full(errno)) {
            sink->no_space = true;
            sink->problem = "the disk filled while the game was copied";
        } else {
            sink->failed = true;
            sink->problem = "the copy could not be written";
        }
        return false;
    }
    oa::base::sha256::update(sink->hasher, std::span<const uint8_t>(bytes.data() + at, put));
    sink->written += put;
    if (sink->request->on_chunk != nullptr)
        sink->request->on_chunk(sink->request->chunk_context, sink->prefix + sink->written);
    return true;
}

struct HashSink {
    oa::base::sha256::Hasher hasher{};
};

bool hash_bytes(void* context, std::span<const uint8_t> bytes) {
    auto* sink = static_cast<HashSink*>(context);
    oa::base::sha256::update(sink->hasher, bytes);
    return true;
}

[[nodiscard]] bool
listed_size(inno::Reader& reader, std::string_view name, uint64_t& size, std::string* error) {
    std::vector<inno::File> files;
    if (!reader.list(files, error))
        return false;
    for (const inno::File& file : files) {
        if (bundles::same_path(file.path, name)) {
            size = file.size;
            return true;
        }
    }
    set_error(error, "the file could not be found");
    return false;
}

} // namespace

struct WindowsInstallerSource::State {
    fs::path path;
    std::unique_ptr<inno::Reader> reader;
    bool known_hash{true};
    bool opened{};
};

WindowsInstallerSource::WindowsInstallerSource(
    fs::path file, [[maybe_unused]] std::span<const bundles::Bundle> bundles, InstallerCheck check
)
    : state_(std::make_unique<State>()) {
    state_->path = std::move(file);
    state_->known_hash = check.known_hash;
}

WindowsInstallerSource::~WindowsInstallerSource() = default;

std::string WindowsInstallerSource::origin() const {
    return path_to_utf8(state_->path);
}

bool WindowsInstallerSource::open(std::string* error) {
    if (state_->opened)
        return true;
    std::error_code failure;
    if (!fs::is_regular_file(state_->path, failure) || failure) {
        set_error(error, k_unreadable);
        return false;
    }
    const uint64_t size = fs::file_size(state_->path, failure);
    if (failure) {
        set_error(error, k_unreadable);
        return false;
    }
    if (state_->known_hash) {
        const bundles::Installer* known = bundles::find_installer(size);
        if (known == nullptr || known->kind != bundles::InstallerKind::windows) {
            set_error(error, k_unrecognised);
            return false;
        }
        oa::base::sha256::Digest digest{};
        if (!digest_file(state_->path, size, digest)) {
            set_error(error, k_unreadable);
            return false;
        }
        if (!bundles::known_installer_hash(*known, digest)) {
            set_error(error, k_unrecognised);
            return false;
        }
    }
    auto reader = std::make_unique<inno::Reader>();
    if (!reader->open(state_->path, nullptr)) {
        set_error(error, k_unreadable);
        return false;
    }
    state_->reader = std::move(reader);
    state_->opened = true;
    return true;
}

bool WindowsInstallerSource::list(std::vector<ContentSourceFile>& files, std::string* error) {
    files.clear();
    if (!open(error))
        return false;
    std::vector<inno::File> listed;
    if (!state_->reader->list(listed, nullptr)) {
        set_error(error, k_unreadable);
        return false;
    }
    files.reserve(listed.size());
    for (const inno::File& item : listed) {
        ContentSourceFile file;
        file.name = item.path;
        file.size = item.size;
        file.modified = item.modified;
        files.push_back(std::move(file));
    }
    return true;
}

bool WindowsInstallerSource::stream_file(
    const StreamRequest& request, StreamResult& result, std::string* error
) {
    result = {};
    if (!open(error))
        return false;
    uint64_t file_size = 0;
    if (!listed_size(*state_->reader, request.name, file_size, error))
        return false;
    uint64_t prefix = regular_size(request.destination);
    if (prefix > file_size) {
        remove_file(request.destination);
        prefix = 0;
    }
    if (stopped_now(request.stop) && prefix == 0) {
        result.stopped = true;
        return true;
    }

    bool retried = false;
    Sink sink;
    sink.request = &request;
    sink.prefix = prefix;
    if (prefix > 0) {
        sink.existing.reset(oa::platform::open_file(request.destination, "rb"));
        if (!sink.existing) {
            set_error(error, "the copy could not be read");
            return false;
        }
    }

    for (;;) {
        inno::ReadRequest read;
        read.name = request.name;
        read.write = take_bytes;
        read.context = &sink;
        inno::ReadResult produced;
        std::string detail;
        const bool ok = state_->reader->read(read, produced, &detail);
        (void)produced;
        if (sink.mismatch && !retried) {
            retried = true;
            sink = {};
            sink.request = &request;
            remove_file(request.destination);
            continue;
        }
        if (sink.stopped) {
            if (sink.destination && !sync_file(sink.destination.get())) {
                if (disk_is_full(errno)) {
                    result.no_space = true;
                    set_error(error, "the disk filled while the game was copied");
                    return false;
                }
                set_error(error, "the copy could not be stored");
                return false;
            }
            result.stopped = true;
            result.bytes = sink.prefix + sink.written;
            return true;
        }
        if (sink.no_space) {
            result.no_space = true;
            set_error(error, sink.problem);
            return false;
        }
        if (sink.failed || sink.mismatch) {
            set_error(error, sink.problem.empty() ? "the copy could not be written" : sink.problem);
            return false;
        }
        if (!ok) {
            set_error(error, detail.empty() ? "the file could not be read" : detail);
            return false;
        }
        if (!sink.destination && sink.prefix == 0) {
            sink.destination.reset(oa::platform::open_file(request.destination, "wb"));
            if (!sink.destination) {
                set_error(error, "the copy could not be written");
                return false;
            }
        }
        if (sink.destination && !sync_file(sink.destination.get())) {
            if (disk_is_full(errno)) {
                result.no_space = true;
                set_error(error, "the disk filled while the game was copied");
                return false;
            }
            set_error(error, "the copy could not be stored");
            return false;
        }
        result.digest = oa::base::sha256::finish(sink.hasher);
        result.bytes = file_size;
        return true;
    }
}

bool WindowsInstallerSource::hash_file(
    std::string_view name, oa::base::sha256::Digest& digest, std::string* error
) {
    if (!open(error))
        return false;
    HashSink sink;
    inno::ReadRequest read;
    read.name = name;
    read.write = hash_bytes;
    read.context = &sink;
    inno::ReadResult produced;
    std::string detail;
    if (!state_->reader->read(read, produced, &detail) || produced.stopped) {
        set_error(error, detail.empty() ? "the file could not be read" : detail);
        return false;
    }
    digest = oa::base::sha256::finish(sink.hasher);
    return true;
}

bool WindowsInstallerSource::read_prefix(
    std::string_view name, std::span<uint8_t> into, std::string* error
) {
    if (!open(error))
        return false;

    struct Sink {
        std::span<uint8_t> into;
        size_t filled{};
    };

    Sink sink{into, 0};
    const auto write = [](void* context, std::span<const uint8_t> bytes) {
        auto* taken = static_cast<Sink*>(context);
        const size_t room = taken->into.size() - taken->filled;
        const size_t copy = std::min(room, bytes.size());
        if (copy != 0) {
            uint8_t* destination = taken->into.data() + taken->filled;
            std::copy_n(bytes.begin(), copy, destination);
        }
        taken->filled += copy;
        return true;
    };
    inno::ReadRequest read;
    read.name = name;
    read.write = write;
    read.context = &sink;
    inno::ReadResult produced;
    std::string detail;
    if (!state_->reader->read(read, produced, &detail) || produced.stopped) {
        set_error(error, detail.empty() ? "the file could not be read" : detail);
        return false;
    }
    if (sink.filled != into.size()) {
        set_error(error, "the file could not be read");
        return false;
    }
    return true;
}

int run_windows_installer_check(const fs::path& file) {
    WindowsInstallerSource source(file, bundles::bundles());
    std::string problem;
    if (!source.open(&problem)) {
        std::cout << (problem.empty() ? std::string(k_unreadable) : problem) << '\n';
        std::cout << "installer check: FAILED\n";
        return 1;
    }
    SourceDescription described;
    if (!describe_source(source, bundles::bundles(), described, &problem)) {
        std::cout << (problem.empty() ? std::string(k_unreadable) : problem) << '\n';
        std::cout << "installer check: FAILED\n";
        return 1;
    }
    std::cout << "Windows installer: " << path_to_utf8(file) << '\n';
    if (described.bundles.empty()) {
        std::cout << "installer check: FAILED\n";
        return 1;
    }
    bool passed = true;
    for (const std::string& id : described.bundles) {
        std::cout << "bundle " << id << '\n';
        const bundles::Bundle* bundle = bundles::find_bundle(id);
        if (bundle == nullptr) {
            passed = false;
            continue;
        }
        for (const bundles::ContentFile& item : bundle->files) {
            const MatchedContentFile* matched = nullptr;
            for (const MatchedContentFile& candidate : described.matched) {
                if (candidate.bundle_id == id && candidate.copy_name == item.copy_name) {
                    matched = &candidate;
                    break;
                }
            }
            if (matched == nullptr) {
                std::cout << "  " << std::string(item.copy_name) << " missing\n";
                passed = false;
                continue;
            }
            oa::base::sha256::Digest digest{};
            if (!source.hash_file(matched->source_name, digest, &problem)) {
                std::cout << "  " << std::string(item.copy_name) << " could not be read\n";
                passed = false;
                continue;
            }
            const auto hex = oa::base::sha256::to_hex(digest);
            std::cout << "  " << std::string(item.copy_name) << ' ';
            std::cout.write(hex.data(), static_cast<std::streamsize>(hex.size()));
            if (bundles::known_hash(item, digest)) {
                std::cout << " ok\n";
            } else {
                std::cout << " does not match\n";
                passed = false;
            }
        }
    }
    if (!passed) {
        std::cout << "installer check: FAILED\n";
        return 1;
    }
    std::cout << "installer check: passed\n";
    return 0;
}

} // namespace oa::app
