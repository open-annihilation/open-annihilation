// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Read Mac disk images without mounting them. The Commander Pack uses the
// bundle table. Kingdoms uses the application wrapper's Windows drive.
#include "oa/app/game_files/disk_image_source.hpp"
#include "copy_steps.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/data/content_bundles/file_names.hpp"
#include "oa/formats/hfsplus.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/udif.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <unordered_map>
#include <utility>
#include <vector>

namespace oa::app {

using namespace copy_steps;

namespace {

namespace bundles = oa::data::content_bundles;
namespace fs = std::filesystem;

constexpr std::size_t k_list_limit = 100000;
constexpr uint32_t k_root_id = 2;

struct ListedFile {
    std::string name;
    uint64_t size{};
    int64_t modified{};
    uint32_t id{};
};

struct FileRead {
    std::FILE* file{};
    uint64_t size{};
};

[[nodiscard]] bool ascii_equal(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        unsigned char one = static_cast<unsigned char>(left[index]);
        unsigned char other = static_cast<unsigned char>(right[index]);
        if (one >= 'A' && one <= 'Z')
            one = static_cast<unsigned char>(one - 'A' + 'a');
        if (other >= 'A' && other <= 'Z')
            other = static_cast<unsigned char>(other - 'A' + 'a');
        if (one != other)
            return false;
    }
    return true;
}

[[nodiscard]] int directory_steps(std::string_view path) noexcept {
    int steps = 0;
    for (char mark : path) {
        if (mark == '/' || mark == '\\')
            ++steps;
    }
    return steps;
}

[[nodiscard]] bool contains_folded(std::string_view text, std::string_view needle) noexcept {
    if (needle.size() > text.size())
        return false;
    for (std::size_t index = 0; index + needle.size() <= text.size(); ++index) {
        if (ascii_equal(text.substr(index, needle.size()), needle))
            return true;
    }
    return false;
}

[[nodiscard]] bool read_image(void* context, uint64_t offset, uint8_t* out, std::size_t count) {
    auto* file = static_cast<FileRead*>(context);
    if (file == nullptr || file->file == nullptr)
        return false;
    if (offset > file->size || static_cast<uint64_t>(count) > file->size - offset)
        return false;
    return seek_file(file->file, offset) && read_exact(file->file, {out, count});
}

[[nodiscard]] bool read_disk(void* context, uint64_t offset, uint8_t* out, std::size_t count) {
    auto* image = static_cast<oa::formats::udif::Image*>(context);
    std::string error;
    return image != nullptr && image->read(offset, std::span<uint8_t>(out, count), &error);
}

} // namespace

struct DiskImageContentSource::State {
    FileRead file{};
    oa::formats::udif::Image image;
    oa::formats::hfsplus::Volume volume;
    std::vector<ListedFile> listed;
    std::unordered_map<uint32_t, const oa::formats::hfsplus::CatalogItem*> items;

    ~State() {
        if (file.file != nullptr)
            std::fclose(file.file);
    }

    [[nodiscard]] const oa::formats::hfsplus::CatalogItem* find_id(uint32_t id) const {
        const auto found = items.find(id);
        return found == items.end() ? nullptr : found->second;
    }

    [[nodiscard]] std::string folder_path(uint32_t id) const {
        std::vector<std::string> parts;
        for (int hop = 0; hop < 1024 && id != k_root_id && id != 1 && id != 0; ++hop) {
            const oa::formats::hfsplus::CatalogItem* item = find_id(id);
            if (item == nullptr)
                break;
            parts.push_back(item->name);
            id = item->parent;
        }
        std::string path;
        for (std::size_t index = parts.size(); index > 0; --index) {
            if (!path.empty())
                path.push_back('/');
            path += parts[index - 1];
        }
        return path;
    }

    [[nodiscard]] bool under_root(uint32_t id, uint32_t root, std::string& relative) const {
        std::vector<std::string> parts;
        for (int hop = 0; hop < 1024; ++hop) {
            if (id == root)
                break;
            const oa::formats::hfsplus::CatalogItem* item = find_id(id);
            if (item == nullptr)
                return false;
            parts.push_back(item->name);
            id = item->parent;
            if (id == 0 || id == 1)
                return false;
        }
        if (id != root)
            return false;
        relative.clear();
        for (std::size_t index = parts.size(); index > 0; --index) {
            if (!relative.empty())
                relative.push_back('/');
            relative += parts[index - 1];
        }
        return true;
    }

    [[nodiscard]] const ListedFile* find_listed(std::string_view name) const {
        for (const ListedFile& item : listed) {
            if (ascii_equal(item.name, name))
                return &item;
        }
        return nullptr;
    }
};

DiskImageContentSource::DiskImageContentSource(
    fs::path image, std::span<const bundles::Bundle> bundles, DiskImageOptions options
)
    : image_(std::move(image)), bundles_(bundles), options_(options) {
}

DiskImageContentSource::~DiskImageContentSource() = default;

std::string DiskImageContentSource::origin() const {
    return path_to_utf8(image_);
}

fs::path DiskImageContentSource::disk_root() const {
    return {};
}

bool DiskImageContentSource::open(std::string* error) {
    if (state_ != nullptr)
        return true;
    std::error_code failure;
    const uint64_t size = fs::file_size(image_, failure);
    if (failure || !fs::is_regular_file(image_, failure)) {
        set_error(error, "The disk image could not be read");
        return false;
    }
    if (options_.require_known_installer) {
        const bundles::Installer* installer = bundles::find_installer(size);
        if (installer == nullptr || installer->kind != bundles::InstallerKind::older_mac) {
            set_error(error, "This file is not the disk image for older Macs");
            return false;
        }
    }
    auto state = std::make_unique<State>();
    state->file.file = oa::platform::open_file(image_, "rb");
    state->file.size = size;
    if (state->file.file == nullptr) {
        set_error(error, "The disk image could not be read");
        return false;
    }
    if (options_.require_known_installer) {
        const bundles::Installer* installer = bundles::find_installer(size);
        oa::base::sha256::Digest digest{};
        if (!digest_file(image_, size, digest)) {
            set_error(error, "The disk image could not be read");
            return false;
        }
        if (installer == nullptr || !bundles::known_installer_hash(*installer, digest)) {
            set_error(error, "This file is not the disk image for older Macs");
            return false;
        }
    }
    oa::formats::udif::ReadHooks file_hooks;
    file_hooks.context = &state->file;
    file_hooks.read = &read_image;
    if (!state->image.open(file_hooks, size, error))
        return false;
    oa::formats::hfsplus::ReadHooks disk_hooks;
    disk_hooks.context = &state->image;
    disk_hooks.read = &read_disk;
    if (!state->volume.open_disk(disk_hooks, state->image.disk_bytes(), error))
        return false;

    using Item = oa::formats::hfsplus::CatalogItem;
    for (const auto& item : state->volume.catalog()) {
        if (item.kind == Item::Kind::file || item.kind == Item::Kind::folder)
            state->items.emplace(item.id, &item);
    }

    struct Tally {
        uint32_t id{};
        int votes{};
        int score{};
    };

    uint32_t root{};
    std::vector<Tally> tallies;
    for (const oa::formats::hfsplus::CatalogItem& item : state->volume.catalog()) {
        if (item.kind != oa::formats::hfsplus::CatalogItem::Kind::file || item.symlink)
            continue;
        if (options_.kingdoms_wrapper) {
            if (ascii_equal(item.name, "data.hpi")) {
                // The outer launcher keeps the application with the drive inside
                // Contents/Resources/game. Ignore loose archives beside either one.
                const auto* folder = state->find_id(item.parent);
                constexpr std::string_view drive =
                    ".app/Contents/Resources/drive_c/Program Files/GOG.com";
                if (folder && folder->kind == Item::Kind::folder &&
                    state->folder_path(folder->parent).ends_with(drive)) {
                    root = item.parent;
                    break;
                }
            }
            continue;
        }
        for (const bundles::Bundle& bundle : bundles_) {
            for (const bundles::ContentFile& file : bundle.files) {
                if (file.size != item.data_bytes ||
                    !ascii_equal(item.name, bundles::last_name(file.copy_name)))
                    continue;
                uint32_t ancestor = item.parent;
                bool reached = true;
                const int steps = directory_steps(file.copy_name);
                for (int step = 0; step < steps; ++step) {
                    const oa::formats::hfsplus::CatalogItem* folder = state->find_id(ancestor);
                    if (folder == nullptr ||
                        folder->kind != oa::formats::hfsplus::CatalogItem::Kind::folder) {
                        reached = false;
                        break;
                    }
                    ancestor = folder->parent;
                }
                if (!reached || ancestor == 0)
                    continue;
                Tally* tally = nullptr;
                for (Tally& candidate : tallies) {
                    if (candidate.id == ancestor) {
                        tally = &candidate;
                        break;
                    }
                }
                if (tally == nullptr) {
                    const std::string path = state->folder_path(ancestor);
                    Tally added;
                    added.id = ancestor;
                    added.score = (contains_folded(path, "drive_c") ? 2 : 0) +
                                  (contains_folded(path, "Contents/Resources/game") ? 1 : 0);
                    tallies.push_back(added);
                    tally = &tallies.back();
                }
                ++tally->votes;
            }
        }
    }
    const Tally* best = nullptr;
    for (const Tally& tally : tallies) {
        if (best == nullptr || tally.votes > best->votes ||
            (tally.votes == best->votes && tally.score > best->score))
            best = &tally;
    }
    if (best)
        root = best->id;
    if (!root) {
        set_error(error, "This disk image does not contain the game files");
        return false;
    }
    for (const oa::formats::hfsplus::CatalogItem& item : state->volume.catalog()) {
        if (item.kind != oa::formats::hfsplus::CatalogItem::Kind::file || item.symlink)
            continue;
        if (state->listed.size() >= k_list_limit) {
            set_error(error, "The disk image could not be read");
            return false;
        }
        ListedFile listed;
        if (!state->under_root(item.id, root, listed.name) || listed.name.empty())
            continue;
        listed.size = item.data_bytes;
        listed.modified = item.modified;
        listed.id = item.id;
        state->listed.push_back(std::move(listed));
    }
    state_ = std::move(state);
    return true;
}

bool DiskImageContentSource::kingdoms_archive(std::string_view name) const {
    const auto* file = state_ ? state_->find_listed(name) : nullptr;
    constexpr std::size_t version = offsetof(oa::formats::hpi::HeaderV2, version);
    std::array<uint8_t, version + sizeof(uint32_t)> header{};
    if (!file || !state_->volume.read_file(file->id, 0, header, nullptr))
        return false;
    return oa::base::bytes::load_le32(header.data()) == oa::formats::hpi::HeaderMarker &&
           oa::base::bytes::load_le32(header.data() + version) == oa::formats::hpi::VersionV2;
}

bool DiskImageContentSource::list(std::vector<ContentSourceFile>& files, std::string* error) {
    if (!open(error))
        return false;
    files.clear();
    files.reserve(state_->listed.size());
    for (const ListedFile& item : state_->listed) {
        ContentSourceFile file;
        file.name = item.name;
        file.size = item.size;
        file.modified = item.modified;
        files.push_back(std::move(file));
    }
    return true;
}

bool DiskImageContentSource::hash_file(
    std::string_view name, oa::base::sha256::Digest& digest, std::string* error
) {
    if (!open(error))
        return false;
    const ListedFile* listed = state_->find_listed(name);
    if (listed == nullptr) {
        set_error(error, "The file could not be found");
        return false;
    }
    oa::base::sha256::Hasher hasher;
    std::vector<uint8_t> buffer(64 * 1024);
    uint64_t got = 0;
    while (got < listed->size) {
        const uint64_t step = std::min<uint64_t>(buffer.size(), listed->size - got);
        const std::size_t want = static_cast<std::size_t>(step);
        if (!state_->volume.read_file(
                listed->id, got, std::span<uint8_t>(buffer.data(), want), error
            )) {
            if (error != nullptr && error->empty())
                set_error(error, "The file could not be read");
            return false;
        }
        oa::base::sha256::update(hasher, std::span<const uint8_t>(buffer.data(), want));
        got += want;
    }
    digest = oa::base::sha256::finish(hasher);
    return true;
}

bool DiskImageContentSource::stream_file(
    const StreamRequest& request, StreamResult& result, std::string* error
) {
    result = {};
    if (!open(error))
        return false;
    const ListedFile* listed = state_->find_listed(request.name);
    if (listed == nullptr) {
        set_error(error, "The file could not be found");
        return false;
    }
    const auto read = [&](uint64_t offset, std::span<uint8_t> out, std::string* why) {
        if (state_->volume.read_file(listed->id, offset, out, why))
            return true;
        if (why != nullptr && why->empty())
            *why = "The file could not be read";
        return false;
    };
    if (stream_from(request, listed->size, read, result, error))
        return true;
    // This source's reasons begin with a capital.
    if (error != nullptr && !error->empty() && error->front() == 't')
        error->front() = 'T';
    return false;
}

int run_older_mac_installer_check(const fs::path& image) {
    std::cout << "installer check: " << path_to_utf8(image) << '\n';
    DiskImageContentSource source(image, bundles::bundles());
    SourceDescription described;
    std::string error;
    if (!describe_source(source, bundles::bundles(), described, &error)) {
        std::cout << "installer check: FAILED: " << error << '\n';
        return 1;
    }
    // A bundle with no file in the image is not part of this installer.
    if (described.bundles.empty()) {
        std::cout << "installer check: FAILED: This disk image does not contain the game files\n";
        return 1;
    }
    bool matches = true;
    for (const std::string& id : described.bundles) {
        std::cout << "bundle " << id << '\n';
        const bundles::Bundle* bundle = bundles::find_bundle(id);
        if (bundle == nullptr) {
            matches = false;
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
                matches = false;
                std::cout << "missing " << item.copy_name << '\n';
                continue;
            }
            oa::base::sha256::Digest digest{};
            if (!source.hash_file(matched->source_name, digest, &error)) {
                std::cout << "installer check: FAILED: " << error << '\n';
                return 1;
            }
            const bool known = bundles::known_hash(item, digest);
            if (!known)
                matches = false;
            const auto hex = oa::base::sha256::to_hex(digest);
            std::cout << "  " << item.copy_name << ' ' << matched->size << ' '
                      << std::string(hex.data(), hex.size()) << (known ? " ok" : " differs")
                      << '\n';
        }
    }
    if (!matches) {
        std::cout << "installer check: FAILED: a file is missing or differs\n";
        return 1;
    }
    std::cout << "installer check: passed\n";
    return 0;
}

} // namespace oa::app
