// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A package's files unpacked into a staging folder inside its kind's root, a
// piece at a time.

#include "files.hpp"
#include "package_file.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/package_install.hpp"
#include "oa/base/sha256.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app::package_install {

namespace fs = std::filesystem;
namespace zip = oa::formats::zip;

namespace {

/// The most package bytes one read takes, so that a step's time is looked at often.
constexpr uint64_t read_piece_bytes = uint64_t{64} << 10;

} // namespace

struct Unpacking::State {
    const Package* package{};
    fs::path root{};
    std::string target{};
    fs::path staging{};
    UnpackHooks hooks{};
    RootHold hold{};
    detail::PackageFile file{};
    Origin origin{}; ///< written into staging once the files are, its hash filled in
    /// The SHA-256 the origin brought, checked when the file has been hashed.
    std::optional<oa::base::sha256::Digest> expected_hash{};
    oa::base::sha256::Hasher hasher{};
    std::array<uint8_t, read_piece_bytes> hash_piece{};
    bool hash_done{};             ///< the package file's SHA-256 is known
    bool origin_written{};        ///< .oa-origin.yaml is in staging
    uint64_t checked_bytes{};     ///< package-file bytes hashed
    uint64_t archive_bytes{};     ///< the package file's size
    std::size_t next_folder{};    ///< the next of package->folders to make
    std::size_t next{};           ///< the next of package->files to unpack
    std::size_t next_sync{};      ///< the next folder to sync: 0 staging, then package->folders
    bool file_open{};             ///< an entry is being written
    zip::EntryStream entry{};     ///< the entry being read
    NewFile out{};                ///< the file being written
    fs::path out_path{};          ///< its path
    uint64_t done_bytes{};        ///< uncompressed bytes written
    uint64_t entry_done_before{}; ///< done_bytes when the entry started
    std::vector<fs::path> discards{};
    bool finished{}; ///< every file is in staging, or it stopped
    bool failed{};   ///< it stopped
};

Unpacking::Unpacking() = default;
Unpacking::~Unpacking() = default;

namespace {

/// The most time a step works.
constexpr std::chrono::milliseconds time_a_step{4};

/// Returns a problem.
///
/// @param refusal why
/// @param subject what it names
/// @param detail English, for the log
/// @return the problem
Problem problem_of(Refusal refusal, std::string subject = {}, std::string detail = {}) {
    Problem problem{};
    problem.refusal = refusal;
    problem.subject = std::move(subject);
    problem.detail = std::move(detail);
    return problem;
}

/// Returns the bytes free on the disk holding a folder.
///
/// @param hooks the stand-in
/// @param folder the folder
/// @return the bytes; 0 when the system does not say
uint64_t free_bytes(const UnpackHooks& hooks, const fs::path& folder) {
    if (hooks.available != nullptr)
        return hooks.available(hooks.context, folder);
    std::error_code error;
    const fs::space_info space = fs::space(folder, error);
    return error ? 0 : static_cast<uint64_t>(space.available);
}

} // namespace

void Unpacking::discard_staging() noexcept {
    if (!state_)
        return;
    State& state = *state_;
    try {
        state.file_open = false;
        state.out.close();
        std::error_code error;
        if (state.staging.empty() || !fs::exists(fs::symlink_status(state.staging, error)))
            return;
        for (uint32_t number = 1;; ++number) {
            const FolderNames names = folder_names(*state.package->kind);
            const fs::path to =
                state.root /
                detail::path_of(names.discard + state.target + "-" + std::to_string(number));
            if (fs::exists(fs::symlink_status(to, error)))
                continue;
            rename_exclusively(state.staging, to, error);
            if (!error)
                state.discards.push_back(to);
            else
                detail::log_line(
                    "cannot move " + detail::utf8_of(state.staging) +
                    " aside to be deleted: " + error.message()
                );
            return;
        }
    } catch (const std::exception& failure) {
        detail::log_line(std::string("cannot move the staging folder aside: ") + failure.what());
    }
}

bool Unpacking::start(
    const Package& package,
    const fs::path& root,
    std::string_view target,
    const InstalledPackage& expected,
    const Origin& origin,
    Problem& problem,
    const UnpackHooks& hooks
) {
    problem = Problem{};
    state_.reset();
    if (package.kind == nullptr) {
        problem = problem_of(Refusal::unknown_kind);
        return false;
    }
    try {
        detail::note_kind(*package.kind);
        // One plain folder of the root, so that the staging folder and the
        // target can only be folders the root holds.
        if (!plain_folder_name(target)) {
            problem = problem_of(
                Refusal::unsafe_name,
                std::string(target),
                "the name is not one plain folder of the root"
            );
            return false;
        }
        const FolderNames names = folder_names(*package.kind);
        auto state = std::make_unique<State>();
        state->package = &package;
        state->root = root;
        state->target = std::string(target);
        state->hooks = hooks;
        state->origin = origin;
        state->expected_hash = origin.sha256;
        std::error_code error;
        fs::create_directories(root, error);
        if (error) {
            problem = problem_of(
                Refusal::not_placed, {}, "cannot make the root folder: " + error.message()
            );
            return false;
        }
        state->hold = hold_root(*package.kind, root);
        if (!state->hold) {
            problem = problem_of(Refusal::busy);
            return false;
        }
        const fs::path folder = root / detail::path_of(target);
        const InstalledPackage held = package.kind->read_installed != nullptr
                                          ? package.kind->read_installed(folder)
                                          : InstalledPackage{};
        if (!same_package(held, expected)) {
            problem = problem_of(Refusal::changed, std::string(target));
            return false;
        }
        const uint64_t needed = package.unpacked_bytes + free_space_margin;
        const uint64_t available = free_bytes(hooks, root);
        if (available < needed) {
            problem = problem_of(Refusal::no_space);
            problem.size_bytes = needed;
            problem.limit_bytes = available;
            return false;
        }
        state->staging = root / detail::path_of(names.staging + std::string(target));
        // The longest path a file of the package takes in staging, which is
        // longer than the target's, keeps path_room to spare.
        std::size_t longest_name = 0;
        for (const PackagedFile& packaged : package.files)
            longest_name = std::max(longest_name, detail::path_of(packaged.name).native().size());
        if (const std::string why = path_length_problem(
                state->staging, longest_name + 1 + static_cast<std::size_t>(path_room)
            );
            !why.empty()) {
            problem = problem_of(Refusal::path_too_long, {}, why);
            return false;
        }
        // An earlier staging folder goes, and this one is made afresh.
        state_ = std::move(state);
        if (fs::exists(fs::symlink_status(state_->staging, error)))
            discard_staging();
        State* made = state_.get();
        if (!fs::create_directory(made->staging, error) || error) {
            problem = problem_of(
                Refusal::not_placed,
                {},
                "cannot make " + detail::utf8_of(made->staging) + ": " + error.message()
            );
            made->finished = true;
            made->failed = true;
            made->hold.reset();
            return false;
        }
        if (!made->file.open(package.file)) {
            discard_staging();
            problem = problem_of(Refusal::unreadable, {}, "the file cannot be opened again");
            made->finished = true;
            made->failed = true;
            made->hold.reset();
            return false;
        }
        made->archive_bytes = made->file.bytes;
        return true;
    } catch (const std::exception& failure) {
        problem = problem_of(Refusal::not_placed, {}, failure.what());
        return false;
    }
}

zip::StreamStep Unpacking::step(uint64_t budget, Problem& problem) {
    problem = Problem{};
    if (!state_ || state_->failed)
        return zip::StreamStep::failed;
    if (state_->finished)
        return zip::StreamStep::done;
    State& state = *state_;
    const Package& package = *state.package;
    const auto stop = [&](Problem why) {
        problem = std::move(why);
        discard_staging();
        state.finished = true;
        state.failed = true;
        state.hold.reset();
        detail::log_line(
            package.file_name +
            ": unpacking stopped: " + (problem.detail.empty() ? problem.subject : problem.detail)
        );
        return zip::StreamStep::failed;
    };
    try {
        const auto started = std::chrono::steady_clock::now();
        const uint64_t allowed = std::max<uint64_t>(budget, 1);
        uint64_t used = 0;
        // At least one piece of work, then on while the budget and the time last.
        while (used < allowed &&
               (used == 0 || std::chrono::steady_clock::now() - started < time_a_step)) {
            if (!state.hash_done) {
                // The package file, once, in pieces: each byte counts, and
                // the reads seek, so the entries are read afterwards as before.
                if (state.checked_bytes >= state.archive_bytes) {
                    const oa::base::sha256::Digest digest = oa::base::sha256::finish(state.hasher);
                    if (state.expected_hash && *state.expected_hash != digest)
                        return stop(
                            problem_of(Refusal::damaged, {}, "its SHA-256 is not the catalogue's")
                        );
                    state.origin.sha256 = digest;
                    state.hash_done = true;
                    continue;
                }
                const uint64_t room = allowed - used;
                const uint64_t left = state.archive_bytes - state.checked_bytes;
                const uint64_t take = std::min(left, std::min(room, read_piece_bytes));
                const zip::SourceHooks source = state.file.source();
                const std::span<uint8_t> piece{
                    state.hash_piece.data(), static_cast<std::size_t>(take)
                };
                if (source.read_at == nullptr ||
                    !source.read_at(source.context, state.checked_bytes, piece))
                    return stop(
                        problem_of(Refusal::unreadable, {}, "the package file cannot be read")
                    );
                oa::base::sha256::update(state.hasher, piece);
                state.checked_bytes += take;
                used += take;
                if (state.checked_bytes >= state.archive_bytes) {
                    const oa::base::sha256::Digest digest = oa::base::sha256::finish(state.hasher);
                    if (state.expected_hash && *state.expected_hash != digest)
                        return stop(
                            problem_of(Refusal::damaged, {}, "its SHA-256 is not the catalogue's")
                        );
                    state.origin.sha256 = digest;
                    state.hash_done = true;
                }
            } else if (state.next_folder < package.folders.size()) {
                // The folders first, each made anew: a folder whose name the
                // file system folds to one made already is refused.
                const std::string& name = package.folders[state.next_folder];
                const fs::path folder = state.staging / detail::path_of(name);
                std::error_code error;
                if (!fs::create_directory(folder, error))
                    return stop(
                        error
                            ? problem_of(
                                  Refusal::not_placed,
                                  name,
                                  "cannot make " + detail::utf8_of(folder) + ": " + error.message()
                              )
                            : problem_of(Refusal::case_clash, name)
                    );
                ++state.next_folder;
                used += unpack_entry_cost;
            } else if (state.file_open || state.next < package.files.size()) {
                const PackagedFile& packaged = package.files[state.next];
                if (!state.file_open) {
                    const zip::StreamEntry& entry = package.directory.entries[packaged.entry];
                    if (entry.directory) {
                        // Made with the folders.
                        ++state.next;
                        continue;
                    }
                    const fs::path path = state.staging / detail::path_of(packaged.name);
                    if (state.hooks.before_file != nullptr)
                        state.hooks.before_file(state.hooks.context, path);
                    std::error_code error;
                    if (!state.out.create(path, error))
                        return stop(
                            error == std::errc::file_exists
                                ? problem_of(Refusal::case_clash, packaged.name)
                                : problem_of(
                                      Refusal::not_placed,
                                      packaged.name,
                                      "cannot make " + detail::utf8_of(path) + ": " +
                                          error.message()
                                  )
                        );
                    zip::ZipError zip_error{};
                    if (!state.entry.open(state.file.source(), state.file.bytes, entry, zip_error))
                        return stop(problem_of(
                            Refusal::damaged,
                            packaged.name,
                            zip::zip_status_message(zip_error.status)
                        ));
                    state.out_path = path;
                    state.file_open = true;
                    state.entry_done_before = state.done_bytes;
                    used += unpack_entry_cost;
                    continue;
                }
                const zip::SinkHooks sink{
                    &state, [](void* context, std::span<const uint8_t> bytes) {
                        auto& self = *static_cast<State*>(context);
                        if (!self.out.write(bytes))
                            return false;
                        self.done_bytes += bytes.size();
                        return true;
                    }
                };
                zip::ZipError zip_error{};
                const uint64_t before = state.entry.input_done();
                const zip::StreamStep read =
                    state.entry.step(sink, std::min(read_piece_bytes, allowed - used), zip_error);
                used += std::max<uint64_t>(state.entry.input_done() - before, 1);
                if (read == zip::StreamStep::failed)
                    return stop(
                        zip_error.status == zip::ZipStatus::write_failed
                            ? problem_of(
                                  Refusal::not_placed,
                                  packaged.name,
                                  "cannot write " + detail::utf8_of(state.out_path)
                              )
                            : problem_of(
                                  Refusal::damaged,
                                  packaged.name,
                                  zip::zip_status_message(zip_error.status)
                              )
                    );
                if (read == zip::StreamStep::done) {
                    if (!state.out.finish())
                        return stop(problem_of(
                            Refusal::not_placed,
                            packaged.name,
                            "cannot finish " + detail::utf8_of(state.out_path)
                        ));
                    state.file_open = false;
                    state.entry = zip::EntryStream();
                    ++state.next;
                }
            } else if (!state.origin_written) {
                // Into staging, before the first sync, so the rename that
                // puts the folder in place carries the record with it.
                const std::string text = origin_text(state.origin);
                if (text.empty() || text.size() > origin_most_bytes)
                    return stop(
                        problem_of(Refusal::not_placed, {}, "the origin record cannot be written")
                    );
                const fs::path path =
                    state.staging / detail::path_of(std::string(origin_file_name));
                std::error_code error;
                if (!state.out.create(path, error))
                    return stop(problem_of(
                        Refusal::not_placed,
                        std::string(origin_file_name),
                        "cannot make " + detail::utf8_of(path) + ": " + error.message()
                    ));
                const auto* bytes = reinterpret_cast<const uint8_t*>(text.data());
                if (!state.out.write({bytes, text.size()}) || !state.out.finish())
                    return stop(problem_of(
                        Refusal::not_placed,
                        std::string(origin_file_name),
                        "cannot finish " + detail::utf8_of(path)
                    ));
                state.origin_written = true;
                used += unpack_entry_cost;
            } else if (state.next_sync <= package.folders.size()) {
                // Every folder reaches the disk before the files are put in
                // place.
                detail::sync_folder(
                    state.next_sync == 0
                        ? state.staging
                        : state.staging / detail::path_of(package.folders[state.next_sync - 1])
                );
                ++state.next_sync;
                used += unpack_entry_cost;
            } else {
                detail::flush_to_storage(state.staging);
                state.finished = true;
                return zip::StreamStep::done;
            }
        }
        return zip::StreamStep::more;
    } catch (const std::exception& failure) {
        return stop(problem_of(Refusal::not_placed, {}, failure.what()));
    }
}

void Unpacking::cancel() noexcept {
    if (!state_)
        return;
    discard_staging();
    state_->finished = true;
    state_->failed = true;
    state_->hold.reset();
}

uint64_t Unpacking::done_bytes() const noexcept {
    return state_ ? state_->done_bytes : 0;
}

uint64_t Unpacking::total_bytes() const noexcept {
    return state_ && state_->package != nullptr ? state_->package->unpacked_bytes : 0;
}

bool Unpacking::checking() const noexcept {
    return state_ && !state_->failed && !state_->finished && !state_->hash_done;
}

uint64_t Unpacking::checked_bytes() const noexcept {
    return state_ ? state_->checked_bytes : 0;
}

uint64_t Unpacking::archive_bytes() const noexcept {
    return state_ ? state_->archive_bytes : 0;
}

fs::path Unpacking::staging() const {
    return state_ ? state_->staging : fs::path();
}

RootHold Unpacking::take_hold() noexcept {
    return state_ ? std::move(state_->hold) : nullptr;
}

const std::vector<fs::path>& Unpacking::discards() const noexcept {
    static const std::vector<fs::path> none;
    return state_ ? state_->discards : none;
}

} // namespace oa::app::package_install
