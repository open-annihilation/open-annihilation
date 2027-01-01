// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/hpi.hpp"

#include "oa/base/fnv1a.hpp"
#include "oa/base/threads.hpp"

#include "oa/formats/sqsh.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <unordered_set>

namespace oa {
namespace {

constexpr uint64_t kMaxDirectorySize = 256ULL << 20;
// A version-2 directory or name block, stored or decoded. Both are held at
// once, so 32 MiB each still fits beside the process on a 256 MB machine.
constexpr uint64_t kMaxV2BlockSize = 32ULL << 20;
// zlib cannot expand a stream by more than 1032 to 1. A declared unpacked
// size past that is not a size the packed bytes can produce.
constexpr uint64_t kZlibExpansion = 1032;
constexpr uint32_t kMaxStoredChunkSize = 1U << 20;
constexpr std::size_t kMaxEntries = 1'000'000;
constexpr std::size_t kMaxDirectoryDepth = 128;
constexpr std::size_t kWildcardStates = 100;
constexpr uint8_t kSquashTypeLimit = 4;
constexpr uint8_t kSquashLz77 = 1;
constexpr uint8_t kSquashZlib = 2;

namespace squash_field {
constexpr std::size_t type = 0x5, scrambled = 0x6, packed_size = 0x7, unpacked_size = 0xb,
                      checksum = 0xf;
} // namespace squash_field

constexpr const char* kSquashNames[] = {
    "SQUASHERR_OK",
    "SQUASHERR_BADHEADER",
    "SQUASHERR_BADCHECKSUM",
    "SQUASHERR_BADUNPACKSIZE",
    "SQUASHERR_BADUNPACKTYPE",
    "SQUASHERR_BADPACKTYPE",
    "SQUASHERR_BADPARAMS",
};

using base::bytes::DecodeCode;
using base::bytes::DecodeError;
using base::bytes::Decoded;
using base::bytes::load_le32;

char ascii_upper(char value) noexcept {
    return value >= 'a' && value <= 'z' ? static_cast<char>(value - ('a' - 'A')) : value;
}

// Archive data transform `out = position ^ ~in ^ key`; a zero key is a no-op.
void decrypt_at(std::span<uint8_t> bytes, uint8_t key, uint64_t position) noexcept {
    if (key == 0)
        return;
    // A plain pointer keeps the per-byte loop free of calls in unoptimised builds.
    uint8_t* const data = bytes.data();
    const std::size_t size = bytes.size();
    for (std::size_t i = 0; i < size; ++i)
        data[i] = static_cast<uint8_t>(
            static_cast<uint8_t>(position + i) ^ static_cast<uint8_t>(~data[i]) ^ key
        );
}

/// Folds one character of an archive path: ASCII letters in upper case and
/// '\\' as '/'.
///
/// @param value the character
/// @return the folded character
char path_fold(char value) noexcept {
    return value == '\\' ? '/' : ascii_upper(value);
}

/// Continues a 64-bit FNV-1a hash over text folded as path_fold() folds it.
///
/// @param hash the hash so far; base::fnv1a::basis64 to start one
/// @param text the characters hashed next
/// @return the hash with them
uint64_t folded_hash(uint64_t hash, std::string_view text) noexcept {
    for (const char value : text) {
        hash = base::fnv1a::fold64(hash, static_cast<unsigned char>(path_fold(value)));
    }
    return hash;
}

/// Orders archive paths by their characters as path_fold() folds them, a
/// shorter path before a longer one it begins.
///
/// @param left one path
/// @param right the other
/// @return negative when left comes first, zero when they fold alike,
///         positive when right comes first
int folded_compare(std::string_view left, std::string_view right) noexcept {
    const std::size_t common = std::min(left.size(), right.size());
    for (std::size_t i = 0; i < common; ++i) {
        const auto a = static_cast<unsigned char>(path_fold(left[i]));
        const auto b = static_cast<unsigned char>(path_fold(right[i]));
        if (a != b)
            return a < b ? -1 : 1;
    }
    if (left.size() == right.size())
        return 0;
    return left.size() < right.size() ? -1 : 1;
}

/// Compares archive paths as path_fold() folds them.
struct FoldedPathEqual {
    /// Tells whether two paths fold alike.
    ///
    /// @param left one path
    /// @param right the other
    /// @return true when every folded character matches
    bool operator()(std::string_view left, std::string_view right) const noexcept {
        if (left.size() != right.size())
            return false;
        for (std::size_t i = 0; i < left.size(); ++i)
            if (path_fold(left[i]) != path_fold(right[i]))
                return false;
        return true;
    }
};

/// Returns whether a step of opening an archive failed.
///
/// @param error the step's error; code none when it succeeded
/// @return true when it holds an error
bool failed(const DecodeError& error) noexcept {
    return error.code != DecodeCode::none;
}

/// Returns whether `packed` zlib bytes can produce `unpacked` bytes.
///
/// @param packed zlib input actually held
/// @param unpacked declared output size
/// @return true when the output is within 1032 times the input
bool zlib_output_allowed(uint64_t packed, uint64_t unpacked) noexcept {
    if (unpacked == 0)
        return true;
    if (packed == 0 || packed > std::numeric_limits<uint64_t>::max() / kZlibExpansion)
        return false;
    return unpacked <= packed * kZlibExpansion;
}

/// Refuses an unpacked size the cap or the packed bytes cannot allow.
///
/// @param offset archive offset of the block
/// @param held packed bytes actually in the archive
/// @param unpacked declared unpacked size
/// @param cap most bytes that may be allocated
/// @param cap_message static text when `unpacked` is over `cap`
/// @return code none, or limit_exceeded
DecodeError refuse_unpacked(
    uint64_t offset, uint64_t held, uint64_t unpacked, uint64_t cap, const char* cap_message
) noexcept {
    if (unpacked > cap)
        return DecodeError{DecodeCode::limit_exceeded, offset, cap_message};
    if (!zlib_output_allowed(held, unpacked))
        return DecodeError{
            DecodeCode::limit_exceeded, offset, "HPI block expands beyond its packed bytes"
        };
    return {};
}

} // namespace

uint8_t hpi_archive_key(uint8_t header_key) noexcept {
    if (header_key == 0)
        return 0;
    const auto promoted = static_cast<uint32_t>(header_key);
    return static_cast<uint8_t>(~((promoted >> 6U) | (promoted << 2U)));
}

int uncompress_legacy(
    std::span<uint8_t> output, uint32_t* length, std::span<const uint8_t> input
) noexcept {
    z_stream stream{};
    stream.next_in = const_cast<Bytef*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    stream.next_out = output.data();
    stream.avail_out = static_cast<uInt>(std::min<std::size_t>(*length, output.size()));
    int status = inflateInit(&stream);
    if (status != Z_OK)
        return status;
    status = inflate(&stream, Z_FINISH);
    if (status != Z_STREAM_END) {
        inflateEnd(&stream);
        // A stream that has not reached its end is never a success, even
        // where inflate reports progress.
        return status == Z_OK ? Z_BUF_ERROR : status;
    }
    *length = static_cast<uint32_t>(stream.total_out);
    return inflateEnd(&stream);
}

namespace {

// The two bytes that open a zlib stream, and the parts of them read here.
constexpr std::size_t kZlibHeaderBytes = 2;
constexpr unsigned kZlibMethodMask = 0x0FU;
constexpr unsigned kZlibDeflateMethod = 8;
constexpr unsigned kZlibWindowShift = 4;
constexpr unsigned kZlibLargestWindow = 7;
constexpr unsigned kZlibPresetDictionary = 0x20U;
constexpr unsigned kZlibHeaderCheck = 31;
// Inflates deflate data with no zlib header or check value around it.
constexpr int kRawDeflateWindowBits = -15;

// Reads a zlib stream that its packing tool wrote without the four-byte
// check value at its end: the two-byte header is valid, the deflate data
// ends at the input's last byte, and it wrote exactly `expected` bytes.
bool inflate_without_check_value(
    std::span<uint8_t> output, uint32_t expected, std::span<const uint8_t> input
) noexcept {
    if (input.size() <= kZlibHeaderBytes || expected > output.size())
        return false;
    const unsigned method = input[0];
    const unsigned flags = input[1];
    if ((method & kZlibMethodMask) != kZlibDeflateMethod ||
        (method >> kZlibWindowShift) > kZlibLargestWindow || (flags & kZlibPresetDictionary) != 0 ||
        ((method << 8U) | flags) % kZlibHeaderCheck != 0)
        return false;
    const auto deflated = input.subspan(kZlibHeaderBytes);
    z_stream stream{};
    stream.next_in = const_cast<Bytef*>(deflated.data());
    stream.avail_in = static_cast<uInt>(deflated.size());
    stream.next_out = output.data();
    stream.avail_out = static_cast<uInt>(expected);
    if (inflateInit2(&stream, kRawDeflateWindowBits) != Z_OK)
        return false;
    const bool whole = inflate(&stream, Z_FINISH) == Z_STREAM_END && stream.avail_in == 0 &&
                       stream.total_out == expected;
    return inflateEnd(&stream) == Z_OK && whole;
}

} // namespace

formats::hpi::SquashStatus
unsquash_archive_block(std::span<uint8_t> output, std::span<uint8_t> block) noexcept {
    using formats::hpi::SquashStatus;
    if (block.size() < formats::hpi::SQSHHeaderSize ||
        load_le32(block.data()) != formats::hpi::ChunkMarker)
        return SquashStatus::bad_header;
    const uint8_t type = block[squash_field::type];
    if (type >= kSquashTypeLimit)
        return SquashStatus::bad_unpack_type;
    const uint32_t packed = load_le32(block.data() + squash_field::packed_size);
    const uint32_t unpacked = load_le32(block.data() + squash_field::unpacked_size);
    // A packed size past the chunk is reported as a checksum failure.
    if (packed > block.size() - formats::hpi::SQSHHeaderSize)
        return SquashStatus::bad_checksum;
    const auto payload = block.subspan(formats::hpi::SQSHHeaderSize, packed);
    if (formats::sqsh::chunk_checksum(payload) != load_le32(block.data() + squash_field::checksum))
        return SquashStatus::bad_checksum;
    if (block[squash_field::scrambled] != 0)
        formats::sqsh::decrypt_chunk(payload);
    if (unpacked > output.size())
        return SquashStatus::bad_params;
    uint32_t produced = 0;
    if (type == kSquashLz77) {
        const auto decoded = formats::sqsh::decode_lz77_into(payload, output);
        if (decoded.status != formats::sqsh::Lz77Status::ok)
            return SquashStatus::bad_unpack_size;
        produced = static_cast<uint32_t>(decoded.written);
    } else if (type == kSquashZlib) {
        // The stream must end cleanly; `inflated` holds the most it may write
        // until then, and the count it wrote after.
        uint32_t inflated = unpacked;
        if (uncompress_legacy(output, &inflated, payload) == Z_OK)
            produced = inflated;
        // Some packing tools leave the stream's check value off; such a
        // chunk reads when it is otherwise whole.
        else if (inflate_without_check_value(output, unpacked, payload))
            produced = unpacked;
        else
            return SquashStatus::bad_unpack_size;
    } else {
        return SquashStatus::bad_unpack_size;
    }
    return produced == unpacked ? SquashStatus::ok : SquashStatus::bad_unpack_size;
}

const char* squash_status_name(formats::hpi::SquashStatus status) noexcept {
    const auto index = static_cast<std::size_t>(status);
    return index < std::size(kSquashNames) ? kSquashNames[index] : nullptr;
}

bool match_wildcard(std::string_view name, std::string_view pattern) noexcept {
    const auto pattern_at = [&](int index) {
        return index >= 0 && static_cast<std::size_t>(index) < pattern.size()
                   ? pattern[static_cast<std::size_t>(index)]
                   : '\0';
    };
    std::array<int, kWildcardStates> states{};
    int count = 1;
    for (const char raw : name) {
        const char folded = ascii_upper(raw);
        if (folded == '\0')
            break;
        int seen = 0;
        int read = 0;
        int write = count;
        // States appended for a '*' are visited within the same character.
        while (seen < count) {
            const int at = states[static_cast<std::size_t>(read)];
            const char wanted = ascii_upper(pattern_at(at));
            if (wanted == '?' || wanted == folded) {
                states[static_cast<std::size_t>(read)] = at + 1;
            } else if (wanted == '*') {
                if (count < static_cast<int>(kWildcardStates)) {
                    ++count;
                    states[static_cast<std::size_t>(write++)] = at + 1;
                }
            } else {
                --count;
                --write;
                if (count == 0)
                    return false;
                --seen;
                states[static_cast<std::size_t>(read)] = states[static_cast<std::size_t>(write)];
                --read;
            }
            ++seen;
            ++read;
        }
    }
    for (int i = 0; i < count; ++i) {
        const int at = states[static_cast<std::size_t>(i)];
        if (pattern_at(at) == '\0' || (pattern_at(at) == '*' && pattern_at(at + 1) == '\0'))
            return true;
    }
    return false;
}

struct HpiArchive::Impl {
    std::unique_ptr<ArchiveSource> source;
    uint64_t archive_size{};
    uint8_t key{};
    uint32_t version{formats::hpi::VersionV1};
    std::vector<ArchiveNode> nodes;

    // One record a lookup reaches, by the hash of its '/'-joined path.
    struct IndexedPath {
        uint64_t hash{}; ///< folded_hash of the path from base::fnv1a::basis64
        uint32_t node{};
    };

    // Every record a lookup reaches, in order of hash.
    std::vector<IndexedPath> paths;
    // The directory that holds each node; 0 for the root's records and the root.
    std::vector<uint32_t> parents;
    // The lock is held only while a read copies stored bytes from the
    // source; decrypting and decompressing run outside it, so reads on
    // several threads decode at the same time.
    mutable base::threads::Mutex source_lock;

    explicit Impl(std::unique_ptr<ArchiveSource> archive_source) noexcept
        : source(std::move(archive_source)), archive_size(source->size()) {}

    /// Validates the header and trailer and resolves the directory into nodes.
    ///
    /// @return code none, or what is wrong with the archive and where
    [[nodiscard]] DecodeError load() {
        std::array<uint8_t, formats::hpi::HeaderSize> header{};
        if (source->read_at(0, header) != header.size() ||
            load_le32(header.data()) != formats::hpi::HeaderMarker)
            return DecodeError{DecodeCode::bad_signature, 0, "invalid HPI marker"};
        const uint32_t header_version =
            load_le32(header.data() + offsetof(formats::hpi::Header, version));
        if (header_version == formats::hpi::VersionV2)
            return load_v2();
        if (header_version != formats::hpi::VersionV1)
            return DecodeError{
                DecodeCode::unsupported_version,
                offsetof(formats::hpi::Header, version),
                "unsupported HPI version"
            };
        version = formats::hpi::VersionV1;
        if (const auto trailer = check_trailer(); failed(trailer))
            return trailer;

        const uint32_t block_size =
            load_le32(header.data() + offsetof(formats::hpi::Header, directory_size));
        if (block_size < formats::hpi::HeaderSize || block_size > archive_size)
            return DecodeError{
                DecodeCode::out_of_range,
                offsetof(formats::hpi::Header, directory_size),
                "invalid HPI directory bounds"
            };
        if (block_size > kMaxDirectorySize)
            return DecodeError{
                DecodeCode::limit_exceeded,
                offsetof(formats::hpi::Header, directory_size),
                "HPI directory exceeds the 256 MiB safety limit"
            };
        std::vector<uint8_t> block(block_size);
        if (const std::size_t got = source->read_at(0, block); got != block.size())
            return DecodeError{DecodeCode::truncated, got, "truncated HPI directory"};
        key = hpi_archive_key(header[offsetof(formats::hpi::Header, decrypt_key)]);
        decrypt_at(
            std::span(block).subspan(formats::hpi::HeaderSize), key, formats::hpi::HeaderSize
        );

        const uint32_t root = load_le32(header.data() + offsetof(formats::hpi::Header, offset));
        if (root < formats::hpi::HeaderSize)
            return DecodeError{
                DecodeCode::out_of_range,
                offsetof(formats::hpi::Header, offset),
                "HPI root directory overlaps the header"
            };
        nodes.push_back(ArchiveNode{"", formats::hpi::EntryFlagDirectory});
        std::unordered_set<uint32_t> visited;
        if (const auto parsed = parse_directory(block, root, 0, visited, 0); failed(parsed))
            return parsed;
        parents.assign(nodes.size(), 0);
        index_paths(0, base::fnv1a::basis64);
        std::sort(paths.begin(), paths.end(), [](const IndexedPath& a, const IndexedPath& b) {
            return a.hash < b.hash || (a.hash == b.hash && a.node < b.node);
        });
        paths.shrink_to_fit();
        return {};
    }

    /// Records the path of every record a lookup reaches below a directory.
    ///
    /// Of the records of one directory whose names match ignoring ASCII
    /// case, a lookup takes the last, so only that one is recorded and only
    /// its subtree is walked. A name that holds '\\' or '/' never matches
    /// one part of a path and is not recorded.
    ///
    /// @param directory node index of the directory
    /// @param hash folded_hash of the directory's path; unused for the root
    void index_paths(uint32_t directory, uint64_t hash) {
        const ArchiveNode& parent = nodes[directory];
        // The records of each name sit together, ignoring ASCII case, the
        // last of them at the end. Sorting keeps the cost of a directory
        // the same whatever its names hash to.
        std::vector<uint32_t> named;
        named.reserve(parent.child_count);
        for (uint32_t i = 0; i < parent.child_count; ++i) {
            const uint32_t index = parent.first_child + i;
            parents[index] = directory;
            if (nodes[index].name.find_first_of("\\/") == std::string::npos)
                named.push_back(index);
        }
        std::sort(named.begin(), named.end(), [this](uint32_t a, uint32_t b) {
            const int order = folded_compare(nodes[a].name, nodes[b].name);
            return order < 0 || (order == 0 && a < b);
        });
        // The last record of each name, in the directory's order.
        std::vector<uint32_t> last;
        for (std::size_t at = 0; at < named.size(); ++at)
            if (at + 1 == named.size() ||
                !FoldedPathEqual{}(nodes[named[at]].name, nodes[named[at + 1]].name))
                last.push_back(named[at]);
        std::sort(last.begin(), last.end());
        const uint64_t prefix = directory == 0 ? base::fnv1a::basis64 : folded_hash(hash, "/");
        for (const uint32_t index : last) {
            const ArchiveNode& node = nodes[index];
            const uint64_t path_hash = folded_hash(prefix, node.name);
            paths.push_back({path_hash, index});
            if (node.directory())
                index_paths(index, path_hash);
        }
    }

    /// Tells whether a node is the record a path names: its name and those
    /// of the directories above it, matched ignoring ASCII case, joined by
    /// '\\' or '/'.
    ///
    /// @param node an indexed node
    /// @param path the path
    /// @return true when the path names the node
    [[nodiscard]] bool names_node(uint32_t node, std::string_view path) const noexcept {
        std::size_t end = path.size();
        for (uint32_t at = node;;) {
            const std::string& name = nodes[at].name;
            if (end < name.size() ||
                !FoldedPathEqual{}(path.substr(end - name.size(), name.size()), name))
                return false;
            end -= name.size();
            const uint32_t above = parents[at];
            if (above == 0)
                return end == 0;
            if (end == 0 || (path[end - 1] != '\\' && path[end - 1] != '/'))
                return false;
            --end;
            at = above;
        }
    }

    /// Checks that the last 36 bytes equal Trailer, apart from its four year characters.
    ///
    /// @return code none, or bad_signature at the trailer's offset
    [[nodiscard]] DecodeError check_trailer() const {
        const DecodeError missing{
            DecodeCode::bad_signature,
            archive_size < formats::hpi::Trailer.size()
                ? 0
                : archive_size - formats::hpi::Trailer.size(),
            "HPI archive has no copyright trailer"
        };
        if (archive_size < formats::hpi::Trailer.size())
            return missing;
        std::array<uint8_t, formats::hpi::Trailer.size()> tail{};
        if (source->read_at(archive_size - tail.size(), tail) != tail.size())
            return missing;
        std::copy_n(
            formats::hpi::Trailer.begin() + formats::hpi::TrailerYearOffset,
            formats::hpi::TrailerYearBytes,
            tail.begin() + formats::hpi::TrailerYearOffset
        );
        if (!std::equal(tail.begin(), tail.end(), formats::hpi::Trailer.begin()))
            return missing;
        return {};
    }

    /// Reads the NUL-terminated name at a directory-block offset.
    ///
    /// @param block decrypted directory block, header included
    /// @param offset block offset of the name
    /// @param[out] name receives the name
    /// @return code none, or out_of_range for a name outside the block or
    ///         malformed for one with no terminator
    static DecodeError name_at(std::span<const uint8_t> block, uint32_t offset, std::string& name) {
        if (offset >= block.size())
            return DecodeError{
                DecodeCode::out_of_range, offset, "HPI entry name lies outside the directory"
            };
        const auto begin = block.begin() + offset;
        const auto end = std::find(begin, block.end(), uint8_t{0});
        if (end == block.end())
            return DecodeError{DecodeCode::malformed, offset, "unterminated HPI entry name"};
        name.assign(begin, end);
        return {};
    }

    /// Resolves one directory node and its subtree into nodes.
    ///
    /// Children are appended as one contiguous run, then subdirectories are
    /// resolved depth-first.
    ///
    /// @param block decrypted directory block, header included
    /// @param offset block offset of the directory node (count, list offset)
    /// @param owner index of the node that receives the children
    /// @param[in,out] visited directory offsets already resolved
    /// @param depth nesting depth of this directory
    /// @return code none; or, at its block offset, out_of_range for a node,
    ///         list, name or file record outside the directory block, cycle
    ///         for a node reached twice, limit_exceeded for too many entries
    ///         or nesting past the depth limit, or malformed for an
    ///         unterminated name
    /// @quirk A negative count is an empty directory, as in 3.1c.
    [[nodiscard]] DecodeError parse_directory(
        std::span<const uint8_t> block,
        uint32_t offset,
        uint32_t owner,
        std::unordered_set<uint32_t>& visited,
        std::size_t depth
    ) {
        if (depth > kMaxDirectoryDepth)
            return DecodeError{
                DecodeCode::limit_exceeded, offset, "HPI directory nesting exceeds the safety limit"
            };
        // A node reached twice is a cycle or a shared node; both are rejected.
        if (!visited.insert(offset).second)
            return DecodeError{
                DecodeCode::cycle, offset, "HPI directory contains a cycle or reused node"
            };
        if (offset > block.size() || block.size() - offset < sizeof(formats::hpi::DirectoryNode))
            return DecodeError{
                DecodeCode::out_of_range, offset, "HPI directory node lies outside the directory"
            };
        const auto raw_count = static_cast<int32_t>(load_le32(block.data() + offset));
        const uint32_t list = load_le32(block.data() + offset + 4);
        // A negative count is an empty directory.
        const uint32_t count = raw_count > 0 ? static_cast<uint32_t>(raw_count) : 0;
        if (count > kMaxEntries - nodes.size())
            return DecodeError{
                DecodeCode::limit_exceeded, offset, "HPI archive contains too many entries"
            };
        if (list > block.size() ||
            (block.size() - list) / formats::hpi::DirectoryEntrySize < static_cast<uint64_t>(count))
            return DecodeError{
                DecodeCode::out_of_range,
                offset + offsetof(formats::hpi::DirectoryNode, list_offset),
                "HPI directory entry list lies outside the directory"
            };

        const auto first = static_cast<uint32_t>(nodes.size());
        nodes[owner].first_child = first;
        nodes[owner].child_count = count;
        nodes.resize(nodes.size() + count);
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t entry_offset = list + i * formats::hpi::DirectoryEntrySize;
            const uint8_t* entry = block.data() + entry_offset;
            ArchiveNode& node = nodes[first + i];
            if (const auto named = name_at(block, load_le32(entry), node.name); failed(named))
                return named;
            node.flags = entry[offsetof(formats::hpi::DirectoryEntry, type)];
            const uint32_t data =
                load_le32(entry + offsetof(formats::hpi::DirectoryEntry, data_offset));
            if (node.directory()) {
                node.data_offset = data;
                continue;
            }
            if (data > block.size() || block.size() - data < formats::hpi::FileEntrySize)
                return DecodeError{
                    DecodeCode::out_of_range,
                    entry_offset + offsetof(formats::hpi::DirectoryEntry, data_offset),
                    "HPI file record lies outside the directory"
                };
            node.data_offset = load_le32(block.data() + data);
            node.size = load_le32(block.data() + data + offsetof(formats::hpi::FileEntry, size));
            node.compression = block[data + offsetof(formats::hpi::FileEntry, compression)];
        }
        for (uint32_t i = 0; i < count; ++i) {
            if (!nodes[first + i].directory())
                continue;
            const auto child =
                parse_directory(block, nodes[first + i].data_offset, first + i, visited, depth + 1);
            if (failed(child))
                return child;
        }
        return {};
    }

    /// Resolves a path, or the directory of all but its last part.
    ///
    /// @param entry_path '\\'- or '/'-separated path
    /// @param stop_before_last true to resolve the directory that holds the last part
    /// @return the node index, or nullopt
    [[nodiscard]] std::optional<uint32_t>
    walk(std::string_view entry_path, bool stop_before_last) const noexcept {
        if (stop_before_last) {
            const auto separator = entry_path.find_last_of("\\/");
            if (separator == std::string_view::npos)
                return 0u;
            entry_path = entry_path.substr(0, separator);
        }
        const uint64_t hash = folded_hash(base::fnv1a::basis64, entry_path);
        auto at = std::lower_bound(
            paths.begin(), paths.end(), hash, [](const IndexedPath& path, uint64_t wanted) {
                return path.hash < wanted;
            }
        );
        for (; at != paths.end() && at->hash == hash; ++at) {
            if (!names_node(at->node, entry_path))
                continue;
            if (stop_before_last && !nodes[at->node].directory())
                return std::nullopt;
            return at->node;
        }
        return std::nullopt;
    }

    /// Reads stored bytes at `offset` from the source.
    ///
    /// @param offset archive offset of the first byte
    /// @param[out] output receives the bytes
    /// @return the count read; a read past the end of the archive is short
    std::size_t read_stored(uint64_t offset, std::span<uint8_t> output) const {
        const base::threads::LockGuard guard(source_lock);
        return source->read_at(offset, output);
    }

    /// Copies file node `index`'s decoded bytes from `position` into `output`.
    ///
    /// @param index file node index
    /// @param position first decoded byte wanted
    /// @param[out] output receives the bytes
    /// @param chunks the node's chunk table, or null to read it for this call
    /// @return the count copied, short when a stored entry runs past the end
    ///         of the archive; or the error, at its archive offset, of a
    ///         chunk or size table that cannot be read or decoded, or
    ///         out_of_range for a chunk table of another node
    [[nodiscard]] Decoded<uint32_t> read_range(
        uint32_t index,
        uint32_t position,
        std::span<uint8_t> output,
        const formats::hpi::ChunkTable* chunks
    ) const {
        if (index >= nodes.size() || nodes[index].directory())
            return DecodeError{DecodeCode::out_of_range, 0, "HPI node is not a file"};
        const ArchiveNode& node = nodes[index];
        if (position >= node.size || output.empty())
            return 0u;
        const std::size_t wanted = std::min<std::size_t>(output.size(), node.size - position);
        if (node.compression == 0) {
            const uint64_t at = static_cast<uint64_t>(node.data_offset) + position;
            const std::size_t got = read_stored(at, output.first(wanted));
            decrypt_at(output.first(got), key, at);
            return static_cast<uint32_t>(got);
        }
        if (version == formats::hpi::VersionV2)
            return read_v2_range(index, position, output.first(wanted));
        formats::hpi::ChunkTable read_now;
        if (chunks == nullptr) {
            auto table = chunk_table(index);
            if (!table.ok())
                return table.error;
            read_now = std::move(*table.value);
            chunks = &read_now;
        } else if (chunks->node != index || chunks->offsets.size() != chunk_count(node) + 1U) {
            return DecodeError{
                DecodeCode::out_of_range, node.data_offset, "HPI chunk table is another entry's"
            };
        }
        return decode_blocks(*chunks, position, output.first(wanted));
    }

    /// Returns how many chunks a compressed file node is stored in.
    ///
    /// @param node the file node
    /// @return its decoded size in 64 KiB blocks, rounded up
    [[nodiscard]] static uint32_t chunk_count(const ArchiveNode& node) noexcept {
        return node.size / formats::hpi::BlockBytes + (node.size % formats::hpi::BlockBytes != 0);
    }

    /// Reads and decrypts a compressed file node's chunk-size table.
    ///
    /// @param index file node index; a compressed file
    /// @return where each chunk is stored; or truncated, at the node's data
    ///         offset, for a table past the end of the archive
    [[nodiscard]] Decoded<formats::hpi::ChunkTable> chunk_table(uint32_t index) const {
        const ArchiveNode& node = nodes[index];
        const uint32_t chunks = chunk_count(node);
        std::vector<uint8_t> table(static_cast<std::size_t>(chunks) * 4U);
        if (read_stored(node.data_offset, table) != table.size())
            return DecodeError{
                DecodeCode::truncated,
                node.data_offset,
                "HPI chunk size table lies past the end of the archive"
            };
        decrypt_at(table, key, node.data_offset);
        formats::hpi::ChunkTable result;
        result.node = index;
        result.offsets.resize(static_cast<std::size_t>(chunks) + 1U);
        // Summed at 64 bits, so stored sizes cannot wrap the offset back
        // into the archive; a chunk past its end reads short.
        uint64_t at = static_cast<uint64_t>(node.data_offset) + table.size();
        for (uint32_t i = 0; i < chunks; ++i) {
            result.offsets[i] = at;
            at += load_le32(table.data() + i * 4U);
        }
        result.offsets[chunks] = at;
        return result;
    }

    /// Decodes the chunks of a compressed file node that hold `output.size()`
    /// bytes from `position` into `output`, in order.
    ///
    /// A chunk wanted whole decodes straight into `output`; one wanted in
    /// part decodes into a buffer of its own, and its part is copied.
    ///
    /// @param chunks the chunk table of a compressed file node
    /// @param position first decoded byte wanted
    /// @param[out] output receives the bytes; within the entry
    /// @return the count decoded; or the error, at its archive offset, of
    ///         a chunk that cannot be read or decoded
    [[nodiscard]] Decoded<uint32_t> decode_blocks(
        const formats::hpi::ChunkTable& chunks, uint32_t position, std::span<uint8_t> output
    ) const {
        // Every byte of this buffer is written before it is read, so it is
        // allocated without being filled, and only once a chunk needs it.
        std::unique_ptr<uint8_t[]> part_bytes;
        std::size_t copied = 0;
        uint32_t cursor = position;
        while (copied < output.size()) {
            const uint32_t block_index = cursor / formats::hpi::BlockBytes;
            const uint32_t offset = cursor % formats::hpi::BlockBytes;
            const std::size_t count =
                std::min<std::size_t>(formats::hpi::BlockBytes - offset, output.size() - copied);
            const bool whole = count == formats::hpi::BlockBytes;
            if (!whole && part_bytes == nullptr)
                part_bytes = std::make_unique_for_overwrite<uint8_t[]>(formats::hpi::BlockBytes);
            const std::span<uint8_t> decoded =
                whole ? output.subspan(copied, formats::hpi::BlockBytes)
                      : std::span<uint8_t>(part_bytes.get(), formats::hpi::BlockBytes);
            const uint64_t at = chunks.offsets[block_index];
            // The difference is one size of the table, so it fits 32 bits.
            const auto stored = static_cast<uint32_t>(chunks.offsets[block_index + 1U] - at);
            if (stored > kMaxStoredChunkSize)
                return DecodeError{
                    DecodeCode::limit_exceeded,
                    at,
                    "stored HPI chunk exceeds the 1 MiB safety limit"
                };
            // Each chunk gets a buffer of exactly its size, so a read past
            // the chunk is a read past the allocation, which the sanitizer
            // build reports.
            const auto chunk_bytes = std::make_unique_for_overwrite<uint8_t[]>(stored);
            const std::span<uint8_t> chunk(chunk_bytes.get(), stored);
            if (read_stored(at, chunk) != chunk.size())
                return DecodeError{
                    DecodeCode::truncated, at, "HPI chunk lies past the end of the archive"
                };
            decrypt_at(chunk, key, at);
            const auto status = unsquash_archive_block(decoded, chunk);
            if (status != formats::hpi::SquashStatus::ok)
                return DecodeError{
                    DecodeCode::malformed,
                    at,
                    squash_status_name(status),
                    static_cast<uint16_t>(status)
                };
            // A decoded chunk holds its unpacked size; the bytes of a short
            // chunk past that read as zero.
            const uint32_t unpacked = load_le32(chunk.data() + squash_field::unpacked_size);
            std::memset(decoded.data() + unpacked, 0, decoded.size() - unpacked);
            if (!whole)
                std::memcpy(output.data() + copied, decoded.data() + offset, count);
            copied += count;
            cursor += static_cast<uint32_t>(count);
        }
        return static_cast<uint32_t>(copied);
    }

    /// Decodes as many whole chunks from `first` as one group holds, at the
    /// same time, onto the end of `bytes`.
    ///
    /// The group's stored bytes are one run of the archive, read at once. It
    /// takes nothing when fewer than two chunks are left for it, when a chunk
    /// is over the size limit, or when any of it cannot be read or decoded;
    /// decode_blocks then decodes the same chunks one at a time and finds the
    /// error, if there is one, at the chunk it belongs to.
    ///
    /// @param chunks the chunk table of a compressed file node
    /// @param first the first chunk wanted
    /// @param parts who runs the decoding
    /// @param[out] room holds the group's stored bytes: ChunkGroupByteLimit,
    ///        or all the entry's chunks when they are fewer
    /// @param[in,out] bytes the entry's bytes before `first`; grows by 64 KiB
    ///        for each chunk decoded
    /// @return the chunks decoded; 0 leaves `bytes` as it was
    [[nodiscard]] uint32_t decode_group(
        const formats::hpi::ChunkTable& chunks,
        uint32_t first,
        const base::threads::PartsHooks& parts,
        std::span<uint8_t> room,
        std::vector<uint8_t>& bytes
    ) const {
        const uint64_t start = chunks.offsets[first];
        const auto last = static_cast<uint32_t>(chunks.offsets.size() - 1U);
        uint32_t count = 0;
        while (first + count < last && count < formats::hpi::ChunkGroupLimit) {
            const uint32_t next = first + count + 1U;
            if (chunks.offsets[next] - chunks.offsets[next - 1U] > kMaxStoredChunkSize ||
                chunks.offsets[next] - start > formats::hpi::ChunkGroupByteLimit)
                break;
            ++count;
        }
        if (count < 2)
            return 0;
        const auto group_bytes = static_cast<std::size_t>(chunks.offsets[first + count] - start);
        if (group_bytes > room.size())
            return 0;
        const auto group = room.first(group_bytes);
        if (read_stored(start, group) != group.size())
            return 0;
        const std::size_t decoded = bytes.size();
        bytes.resize(decoded + std::size_t{count} * formats::hpi::BlockBytes);
        std::atomic<bool> whole{true};
        base::threads::run_parts(parts, count, [&](uint32_t part) noexcept {
            const uint64_t at = chunks.offsets[first + part];
            const auto chunk = group.subspan(
                static_cast<std::size_t>(at - start),
                static_cast<std::size_t>(chunks.offsets[first + part + 1U] - at)
            );
            const auto output = std::span<uint8_t>(bytes).subspan(
                decoded + std::size_t{part} * formats::hpi::BlockBytes, formats::hpi::BlockBytes
            );
            decrypt_at(chunk, key, at);
            if (unsquash_archive_block(output, chunk) != formats::hpi::SquashStatus::ok) {
                whole.store(false, std::memory_order_relaxed);
                return;
            }
            const uint32_t unpacked = load_le32(chunk.data() + squash_field::unpacked_size);
            std::memset(output.data() + unpacked, 0, output.size() - unpacked);
        });
        if (whole.load(std::memory_order_relaxed))
            return count;
        bytes.resize(decoded);
        return 0;
    }

    /// Reads one version-2 block: an SQSH chunk, or the stored bytes when it
    /// does not start with SQSH.
    ///
    /// @param offset archive offset of the block
    /// @param size stored size of the block
    /// @param outside static text when the block is outside the archive
    /// @param limited static text when the block is over the size limit
    /// @param truncated static text when the block cannot be read
    /// @return the decoded bytes
    [[nodiscard]] Decoded<std::vector<uint8_t>> read_v2_block(
        uint32_t offset,
        uint32_t size,
        const char* outside,
        const char* limited,
        const char* truncated
    ) const {
        if (size == 0 || static_cast<uint64_t>(offset) > archive_size ||
            size > archive_size - offset)
            return DecodeError{DecodeCode::out_of_range, offset, outside};
        if (size > kMaxV2BlockSize)
            return DecodeError{DecodeCode::limit_exceeded, offset, limited};
        std::vector<uint8_t> stored(size);
        if (read_stored(offset, stored) != stored.size())
            return DecodeError{DecodeCode::truncated, offset, truncated};
        if (size < 4 || load_le32(stored.data()) != formats::hpi::ChunkMarker)
            return stored;
        if (size < formats::hpi::SQSHHeaderSize)
            return DecodeError{DecodeCode::malformed, offset, "SQUASHERR_BADHEADER"};
        const uint32_t packed = load_le32(stored.data() + squash_field::packed_size);
        const uint32_t unpacked = load_le32(stored.data() + squash_field::unpacked_size);
        const uint64_t payload =
            size > formats::hpi::SQSHHeaderSize ? size - formats::hpi::SQSHHeaderSize : 0;
        const uint64_t held = std::min<uint64_t>(packed, payload);
        if (const auto refused = refuse_unpacked(offset, held, unpacked, kMaxV2BlockSize, limited);
            failed(refused))
            return refused;
        std::vector<uint8_t> decoded(unpacked);
        const auto status = unsquash_archive_block(decoded, stored);
        if (status != formats::hpi::SquashStatus::ok)
            return DecodeError{
                DecodeCode::malformed,
                offset,
                squash_status_name(status),
                static_cast<uint16_t>(status)
            };
        return decoded;
    }

    /// Reads the NUL-terminated name in a version-2 name block.
    ///
    /// @param names the decoded name block
    /// @param offset offset of the name in that block
    /// @param block_at archive offset of the name block, for the error
    /// @param[out] name receives the name
    /// @return code none, or out_of_range or malformed
    static DecodeError
    name_in(std::span<const uint8_t> names, uint32_t offset, uint32_t block_at, std::string& name) {
        if (offset >= names.size())
            return DecodeError{
                DecodeCode::out_of_range,
                static_cast<uint64_t>(block_at) + offset,
                "HPI entry name lies outside the name block"
            };
        const auto begin = names.begin() + offset;
        const auto end = std::find(begin, names.end(), uint8_t{0});
        if (end == names.end())
            return DecodeError{
                DecodeCode::malformed,
                static_cast<uint64_t>(block_at) + offset,
                "unterminated HPI entry name"
            };
        name.assign(begin, end);
        return {};
    }

    /// Resolves one version-2 directory and its subtree into nodes.
    ///
    /// Subdirectories are stored first, then files. A subdirectory's record
    /// is its directory header.
    ///
    /// @param directory the decoded directory block
    /// @param names the decoded name block
    /// @param name_at archive offset of the name block
    /// @param offset offset of this directory in the directory block
    /// @param owner index of the node that receives the children
    /// @param[in,out] visited directory offsets already resolved
    /// @param depth nesting depth of this directory
    /// @return code none, or the directory's error
    [[nodiscard]] DecodeError parse_v2_directory(
        std::span<const uint8_t> directory,
        std::span<const uint8_t> names,
        uint32_t name_at,
        uint32_t offset,
        uint32_t owner,
        std::unordered_set<uint32_t>& visited,
        std::size_t depth
    ) {
        if (depth > kMaxDirectoryDepth)
            return DecodeError{
                DecodeCode::limit_exceeded, offset, "HPI directory nesting exceeds the safety limit"
            };
        if (!visited.insert(offset).second)
            return DecodeError{
                DecodeCode::cycle, offset, "HPI directory contains a cycle or reused node"
            };
        if (offset > directory.size() ||
            directory.size() - offset < formats::hpi::DirectoryRecordSizeV2)
            return DecodeError{
                DecodeCode::out_of_range, offset, "HPI directory node lies outside the directory"
            };
        const auto raw_subs = static_cast<int32_t>(load_le32(directory.data() + offset + 8));
        const auto raw_files = static_cast<int32_t>(load_le32(directory.data() + offset + 12 + 4));
        const uint32_t sub_count = raw_subs > 0 ? static_cast<uint32_t>(raw_subs) : 0;
        const uint32_t file_count = raw_files > 0 ? static_cast<uint32_t>(raw_files) : 0;
        const uint32_t count = sub_count + file_count;
        if (count > kMaxEntries - nodes.size())
            return DecodeError{
                DecodeCode::limit_exceeded, offset, "HPI archive contains too many entries"
            };
        const auto first_sub = static_cast<int32_t>(load_le32(directory.data() + offset + 4));
        const auto first_file = static_cast<int32_t>(load_le32(directory.data() + offset + 12));
        const auto fits = [&](int32_t start, uint32_t records, uint32_t record_size) {
            if (records == 0)
                return true;
            if (start < 0)
                return false;
            const auto at = static_cast<uint32_t>(start);
            const auto bytes = static_cast<uint64_t>(records) * record_size;
            return at <= directory.size() && bytes <= directory.size() - at;
        };
        if (!fits(first_sub, sub_count, formats::hpi::DirectoryRecordSizeV2))
            return DecodeError{
                DecodeCode::out_of_range,
                offset + 4,
                "HPI subdirectory list lies outside the directory"
            };
        if (!fits(first_file, file_count, formats::hpi::FileRecordSizeV2))
            return DecodeError{
                DecodeCode::out_of_range, offset + 12, "HPI file list lies outside the directory"
            };

        const auto first = static_cast<uint32_t>(nodes.size());
        nodes[owner].first_child = first;
        nodes[owner].child_count = count;
        nodes.resize(nodes.size() + count);
        for (uint32_t index = 0; index < sub_count; ++index) {
            const auto at =
                static_cast<uint32_t>(first_sub) + index * formats::hpi::DirectoryRecordSizeV2;
            ArchiveNode& node = nodes[first + index];
            if (const auto named =
                    name_in(names, load_le32(directory.data() + at), name_at, node.name);
                failed(named))
                return named;
            node.flags = formats::hpi::EntryFlagDirectory;
            node.data_offset = at;
        }
        for (uint32_t index = 0; index < file_count; ++index) {
            const auto at =
                static_cast<uint32_t>(first_file) + index * formats::hpi::FileRecordSizeV2;
            const uint8_t* entry = directory.data() + at;
            ArchiveNode& node = nodes[first + sub_count + index];
            if (const auto named = name_in(names, load_le32(entry), name_at, node.name);
                failed(named))
                return named;
            const auto start = static_cast<int32_t>(load_le32(entry + 4));
            const auto decoded = static_cast<int32_t>(load_le32(entry + 8));
            const auto packed = static_cast<int32_t>(load_le32(entry + 12));
            if (start < 0 || decoded < 0 || packed < 0)
                return DecodeError{
                    DecodeCode::out_of_range, at, "HPI file record has a negative size"
                };
            node.data_offset = static_cast<uint32_t>(start);
            node.size = static_cast<uint32_t>(decoded);
            node.compression =
                packed == 0 ? 0 : static_cast<uint8_t>(formats::hpi::CompressionZLib);
            node.stamp = load_le32(entry + 16);
        }
        for (uint32_t index = 0; index < sub_count; ++index) {
            const auto child = parse_v2_directory(
                directory,
                names,
                name_at,
                nodes[first + index].data_offset,
                first + index,
                visited,
                depth + 1
            );
            if (failed(child))
                return child;
        }
        return {};
    }

    /// Validates a version-2 archive and resolves its directory into nodes.
    ///
    /// @return code none, or what is wrong with the archive and where
    [[nodiscard]] DecodeError load_v2() {
        version = formats::hpi::VersionV2;
        key = 0;
        if (const auto trailer = check_trailer(); failed(trailer))
            return trailer;
        std::array<uint8_t, formats::hpi::HeaderSizeV2> header{};
        if (source->read_at(0, header) != header.size())
            return DecodeError{DecodeCode::truncated, 0, "truncated HPI header"};
        const uint32_t directory_at = load_le32(header.data() + 8);
        const uint32_t directory_size = load_le32(header.data() + 12);
        const uint32_t name_at = load_le32(header.data() + 16);
        const uint32_t name_size = load_le32(header.data() + 20);
        auto directory = read_v2_block(
            directory_at,
            directory_size,
            "HPI directory lies outside the archive",
            "HPI directory exceeds the 32 MiB safety limit",
            "truncated HPI directory"
        );
        if (!directory.ok())
            return directory.error;
        auto names = read_v2_block(
            name_at,
            name_size,
            "HPI name block lies outside the archive",
            "HPI name block exceeds the 32 MiB safety limit",
            "truncated HPI name block"
        );
        if (!names.ok())
            return names.error;
        nodes.push_back(ArchiveNode{"", formats::hpi::EntryFlagDirectory});
        std::unordered_set<uint32_t> visited;
        if (const auto parsed =
                parse_v2_directory(*directory.value, *names.value, name_at, 0, 0, visited, 0);
            failed(parsed))
            return parsed;
        parents.assign(nodes.size(), 0);
        index_paths(0, base::fnv1a::basis64);
        std::sort(paths.begin(), paths.end(), [](const IndexedPath& a, const IndexedPath& b) {
            return a.hash < b.hash || (a.hash == b.hash && a.node < b.node);
        });
        paths.shrink_to_fit();
        return {};
    }

    /// Decodes the one SQSH chunk of a version-2 file.
    ///
    /// @param index file node index
    /// @return the decoded bytes
    [[nodiscard]] Decoded<std::vector<uint8_t>> read_v2_chunk(uint32_t index) const {
        const ArchiveNode& node = nodes[index];
        if (node.size > formats::hpi::Version2EntryByteLimit)
            return DecodeError{
                DecodeCode::limit_exceeded,
                node.data_offset,
                "HPI entry exceeds the version 2 size limit"
            };
        if (!formats::hpi::entry_size_allowed(node.size))
            return DecodeError{
                DecodeCode::limit_exceeded,
                node.data_offset,
                "HPI entry exceeds the entry size limit"
            };
        if (static_cast<uint64_t>(node.data_offset) > archive_size ||
            archive_size - node.data_offset < formats::hpi::SQSHHeaderSize)
            return DecodeError{
                DecodeCode::truncated,
                node.data_offset,
                "HPI chunk lies past the end of the archive"
            };
        std::array<uint8_t, formats::hpi::SQSHHeaderSize> header{};
        if (read_stored(node.data_offset, header) != header.size())
            return DecodeError{
                DecodeCode::truncated,
                node.data_offset,
                "HPI chunk lies past the end of the archive"
            };
        if (load_le32(header.data()) != formats::hpi::ChunkMarker)
            return DecodeError{DecodeCode::malformed, node.data_offset, "SQUASHERR_BADHEADER"};
        const uint32_t packed = load_le32(header.data() + squash_field::packed_size);
        const uint32_t unpacked = load_le32(header.data() + squash_field::unpacked_size);
        if (unpacked != node.size)
            return DecodeError{
                DecodeCode::malformed, node.data_offset, "HPI chunk size does not match the entry"
            };
        const uint64_t room = archive_size - node.data_offset - formats::hpi::SQSHHeaderSize;
        const uint64_t held = std::min<uint64_t>(packed, room);
        if (const auto refused = refuse_unpacked(
                node.data_offset,
                held,
                unpacked,
                formats::hpi::Version2EntryByteLimit,
                "HPI entry exceeds the version 2 size limit"
            );
            failed(refused))
            return refused;
        if (packed > formats::hpi::Version2EntryByteLimit)
            return DecodeError{
                DecodeCode::limit_exceeded,
                node.data_offset,
                "stored HPI chunk exceeds the entry size limit"
            };
        const auto stored = static_cast<uint64_t>(formats::hpi::SQSHHeaderSize) + packed;
        if (stored > archive_size - node.data_offset)
            return DecodeError{
                DecodeCode::truncated,
                node.data_offset,
                "HPI chunk lies past the end of the archive"
            };
        std::vector<uint8_t> chunk(static_cast<std::size_t>(stored));
        std::memcpy(chunk.data(), header.data(), header.size());
        if (packed != 0 && read_stored(
                               static_cast<uint64_t>(node.data_offset) + header.size(),
                               std::span<uint8_t>(chunk).subspan(header.size())
                           ) != packed)
            return DecodeError{
                DecodeCode::truncated,
                node.data_offset,
                "HPI chunk lies past the end of the archive"
            };
        std::vector<uint8_t> decoded(unpacked);
        const auto status = unsquash_archive_block(decoded, chunk);
        if (status != formats::hpi::SquashStatus::ok)
            return DecodeError{
                DecodeCode::malformed,
                node.data_offset,
                squash_status_name(status),
                static_cast<uint16_t>(status)
            };
        return decoded;
    }

    /// Copies a range of a version-2 file that is one SQSH chunk.
    ///
    /// @param index file node index
    /// @param position first decoded byte wanted
    /// @param[out] output receives the bytes
    /// @return the count copied, or the chunk's error
    [[nodiscard]] Decoded<uint32_t>
    read_v2_range(uint32_t index, uint32_t position, std::span<uint8_t> output) const {
        auto decoded = read_v2_chunk(index);
        if (!decoded.ok())
            return decoded.error;
        if (position >= decoded.value->size())
            return 0u;
        const auto count = std::min<std::size_t>(output.size(), decoded.value->size() - position);
        std::memcpy(output.data(), decoded.value->data() + position, count);
        return static_cast<uint32_t>(count);
    }
};

std::size_t ArchiveBuffer::read_at(uint64_t offset, std::span<uint8_t> output) {
    if (offset >= bytes_.size())
        return 0;
    const std::size_t count = std::min<std::size_t>(output.size(), bytes_.size() - offset);
    std::memcpy(output.data(), bytes_.data() + offset, count);
    return count;
}

Decoded<HpiArchive> HpiArchive::open(std::unique_ptr<ArchiveSource> source) {
    if (!source)
        return DecodeError{DecodeCode::not_found, 0, "no HPI archive source"};
    auto impl = std::make_unique<Impl>(std::move(source));
    if (const auto error = impl->load(); failed(error))
        return error;
    return HpiArchive(std::move(impl));
}

Decoded<HpiArchive> HpiArchive::open(std::vector<uint8_t> bytes) {
    return open(std::make_unique<ArchiveBuffer>(std::move(bytes)));
}

HpiArchive::HpiArchive(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {
}

HpiArchive::~HpiArchive() = default;
HpiArchive::HpiArchive(HpiArchive&&) noexcept = default;
HpiArchive& HpiArchive::operator=(HpiArchive&&) noexcept = default;

std::span<const ArchiveNode> HpiArchive::nodes() const noexcept {
    return impl_->nodes;
}

std::vector<ArchiveEntry> HpiArchive::entries() const {
    std::vector<ArchiveEntry> result;
    const auto visit =
        [&](const auto& self, uint32_t directory, const std::string& prefix) -> void {
        const ArchiveNode& parent = impl_->nodes[directory];
        for (uint32_t i = 0; i < parent.child_count; ++i) {
            const auto index = parent.first_child + i;
            const ArchiveNode& node = impl_->nodes[index];
            const std::string full = prefix.empty() ? node.name : prefix + "/" + node.name;
            if (node.directory())
                self(self, index, full);
            else
                result.push_back({full, node.size});
        }
    };
    visit(visit, 0, "");
    return result;
}

std::optional<uint32_t> HpiArchive::lookup(std::string_view path) const noexcept {
    return impl_->walk(path, false);
}

std::optional<uint32_t> HpiArchive::lookup_directory(std::string_view path) const noexcept {
    return impl_->walk(path, true);
}

Decoded<uint32_t>
HpiArchive::read_node_range(uint32_t index, uint32_t position, std::span<uint8_t> output) const {
    return impl_->read_range(index, position, output, nullptr);
}

Decoded<uint32_t> HpiArchive::read_node_range(
    uint32_t index,
    uint32_t position,
    std::span<uint8_t> output,
    const formats::hpi::ChunkTable& chunks
) const {
    return impl_->read_range(index, position, output, &chunks);
}

Decoded<formats::hpi::ChunkTable> HpiArchive::read_chunk_table(uint32_t index) const {
    if (index >= impl_->nodes.size() || impl_->nodes[index].directory() ||
        impl_->nodes[index].compression == 0 || impl_->version == formats::hpi::VersionV2)
        return DecodeError{DecodeCode::out_of_range, 0, "HPI node is not a compressed file"};
    return impl_->chunk_table(index);
}

bool HpiArchive::single_chunk(uint32_t index) const noexcept {
    return impl_ != nullptr && index < impl_->nodes.size() && !impl_->nodes[index].directory() &&
           impl_->nodes[index].compression != 0 && impl_->version == formats::hpi::VersionV2;
}

Decoded<std::vector<uint8_t>>
HpiArchive::read_node(uint32_t index, const base::threads::PartsHooks& parts) const {
    if (index >= impl_->nodes.size() || impl_->nodes[index].directory())
        return DecodeError{DecodeCode::out_of_range, 0, "HPI node is not a file"};
    const ArchiveNode& node = impl_->nodes[index];
    if (node.size == 0)
        return std::vector<uint8_t>{};
    if (impl_->version == formats::hpi::VersionV2 && node.compression != 0)
        return impl_->read_v2_chunk(index);
    // The size an entry claims is checked against the archive before any
    // buffer is allocated: stored bytes must lie inside it, and every chunk
    // of a compressed entry needs at least its size-table slot and header.
    if (!formats::hpi::entry_size_allowed(node.size))
        return DecodeError{
            DecodeCode::limit_exceeded, node.data_offset, "HPI entry exceeds the entry size limit"
        };
    const uint64_t chunks =
        node.size / formats::hpi::BlockBytes + (node.size % formats::hpi::BlockBytes != 0);
    const uint64_t least_stored = node.compression == 0
                                      ? node.size
                                      : chunks * (sizeof(uint32_t) + formats::hpi::SQSHHeaderSize);
    if (node.data_offset > impl_->archive_size ||
        least_stored > impl_->archive_size - node.data_offset)
        return DecodeError{
            DecodeCode::truncated, node.data_offset, "HPI entry lies past the end of the archive"
        };
    std::vector<uint8_t> bytes;
    Decoded<uint32_t> read = 0u;
    try {
        if (node.compression == 0) {
            // The archive holds every stored byte, so the buffer is no
            // larger than what it gives.
            bytes.resize(node.size);
            read = impl_->read_range(index, 0, bytes, nullptr);
        } else {
            // Room is set aside for the claimed size, and only the chunks
            // that decode fill it, each decoded straight into its place.
            // A group decodes its last chunk whole too, so it gets a whole
            // block's room, which is trimmed after.
            bool grouped = parts.run != nullptr && chunks > 1;
            bytes.reserve(
                grouped ? static_cast<std::size_t>(chunks) * formats::hpi::BlockBytes : node.size
            );
            auto table = impl_->chunk_table(index);
            if (!table.ok())
                return table.error;
            uint32_t decoded = 0;
            std::unique_ptr<uint8_t[]> room_bytes;
            std::span<uint8_t> room;
            if (grouped) {
                const auto& offsets = table.value->offsets;
                const auto room_size = static_cast<std::size_t>(std::min<uint64_t>(
                    offsets.back() - offsets.front(), formats::hpi::ChunkGroupByteLimit
                ));
                room_bytes = std::make_unique_for_overwrite<uint8_t[]>(room_size);
                room = {room_bytes.get(), room_size};
            }
            while (decoded < node.size) {
                if (grouped) {
                    const uint32_t taken = impl_->decode_group(
                        *table.value, decoded / formats::hpi::BlockBytes, parts, room, bytes
                    );
                    if (taken != 0) {
                        const uint64_t end = decoded + uint64_t{taken} * formats::hpi::BlockBytes;
                        decoded = static_cast<uint32_t>(std::min<uint64_t>(end, node.size));
                        bytes.resize(decoded);
                        continue;
                    }
                    // One chunk is left, or one of the group does not decode:
                    // the rest decodes in order, up to the one that fails.
                    grouped = false;
                }
                const uint32_t count = std::min(node.size - decoded, formats::hpi::BlockBytes);
                bytes.resize(static_cast<std::size_t>(decoded) + count);
                read = impl_->decode_blocks(
                    *table.value, decoded, std::span<uint8_t>(bytes).subspan(decoded, count)
                );
                if (!read.ok())
                    break;
                decoded += count;
            }
            if (read.ok())
                read = decoded;
        }
    } catch (const std::bad_alloc&) {
        return DecodeError{
            DecodeCode::limit_exceeded, node.data_offset, "HPI entry is larger than memory allows"
        };
    }
    if (!read.ok())
        return read.error;
    if (*read.value != node.size)
        return DecodeError{
            DecodeCode::truncated,
            static_cast<uint64_t>(node.data_offset) + *read.value,
            "truncated HPI entry"
        };
    return bytes;
}

Decoded<std::vector<uint8_t>> HpiArchive::read(std::string_view path) const {
    const auto index = lookup(path);
    if (!index || impl_->nodes[*index].directory())
        return DecodeError{DecodeCode::not_found, 0, "HPI entry not found"};
    return read_node(*index);
}

} // namespace oa
