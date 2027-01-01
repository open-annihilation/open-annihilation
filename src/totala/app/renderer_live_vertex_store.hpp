// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/platform/job_pool.hpp"
#include "renderer_live_gpu.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <span>
#include <unordered_map>
#include <vector>

namespace oa::app::renderer_live_gpu {

/// What of a frame's vertices the card already holds. Lists of triangles are
/// split into pieces where their own corners say, so that a list that grows,
/// shrinks or changes in one place splits alike everywhere else, and each
/// piece is known by a digest of its bytes: one the card holds is drawn from
/// where it lies, and only the others are sent.
///
/// The card's room is used round and round. A piece is given up when its
/// place is taken, and never in a frame that uses it.
class VertexStore {
  public:

    /// A piece on the card.
    struct Chunk {
        uint64_t used{}; ///< the last frame that drew it
        uint32_t place{};
        uint32_t count{};
    };

    /// The pieces a list is drawn from, in its order.
    using List = std::vector<Chunk*>;

    struct Key {
        uint64_t first{};
        uint64_t second{};
        bool operator==(const Key&) const = default;
    };

    /// A piece of a list, and where the card has it.
    struct Piece {
        std::size_t first{};
        std::size_t count{};
        Key key{};
        Chunk* held{}; ///< null for one it has not
    };

    /// Vertices to be sent, and their place.
    struct Copy {
        std::span<const Vertex> from{};
        uint32_t place{};
    };

    /// @return the vertices the card's room holds
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

    /// Forgets every piece: every List is of no use from here on.
    ///
    /// @param capacity the vertices the card's room holds
    void clear(std::size_t capacity) {
        by_place_.clear();
        chunks_.clear();
        copies_.clear();
        capacity_ = capacity;
        next_ = 0;
    }

    /// Begins a frame: what it uses from here on stays until the next.
    void begin_frame() {
        ++frame_;
        copies_.clear();
    }

    /// Keeps a list's pieces for this frame.
    void use(const List& list) noexcept {
        for (auto* chunk : list)
            chunk->used = frame_;
    }

    /// Splits a list into its pieces and finds those the card holds, which
    /// stay for this frame.
    ///
    /// @param pool the drawing threads; null for the calling thread alone
    /// @param vertices whole triangles
    /// @param[in,out] pieces where they are added, each counted from the
    ///     list's first vertex
    void find(
        platform::job_pool::Pool* pool, std::span<const Vertex> vertices, std::vector<Piece>& pieces
    ) {
        constexpr std::size_t band_vertices = 3 * 8192;
        const std::size_t bands = (vertices.size() + band_vertices - 1) / band_vertices;
        starts_.resize(std::max(starts_.size(), bands));
        platform::job_pool::run_bands(
            bands > 1 ? pool : nullptr, static_cast<uint32_t>(bands), [&](uint32_t band) {
                auto& starts = starts_[band];
                starts.clear();
                const std::size_t begin = band * band_vertices;
                const std::size_t end = std::min(vertices.size(), begin + band_vertices);
                for (std::size_t at = begin; at < end; at += 3)
                    if (at == 0 || begins_piece(vertices[at]))
                        starts.push_back(at);
            }
        );
        const std::size_t first_piece = pieces.size();
        for (std::size_t band = 0; band < bands; ++band)
            for (const std::size_t start : starts_[band]) {
                if (pieces.size() != first_piece)
                    pieces.back().count = start - pieces.back().first;
                pieces.push_back({start, vertices.size() - start});
            }
        constexpr std::size_t band_pieces = 256;
        const std::size_t count = pieces.size() - first_piece;
        const std::size_t digest_bands = (count + band_pieces - 1) / band_pieces;
        platform::job_pool::run_bands(
            digest_bands > 1 ? pool : nullptr,
            static_cast<uint32_t>(digest_bands),
            [&](uint32_t band) {
                const std::size_t begin = first_piece + band * band_pieces;
                const std::size_t end = std::min(pieces.size(), begin + band_pieces);
                for (std::size_t at = begin; at < end; ++at) {
                    auto& piece = pieces[at];
                    piece.key = digest(vertices.subspan(piece.first, piece.count));
                    if (const auto held = chunks_.find(piece.key); held != chunks_.end())
                        piece.held = &held->second;
                }
            }
        );
        for (std::size_t at = first_piece; at < pieces.size(); ++at)
            if (pieces[at].held != nullptr)
                pieces[at].held->used = frame_;
    }

    /// Gives the pieces the card lacks a place, in what this frame does not
    /// use, and lists them to be sent (copies).
    ///
    /// @param vertices the list they were found in
    /// @param pieces its pieces (find)
    /// @param[in,out] list where they are added
    /// @return false when they do not fit: the store is to be cleared, and
    ///     every list found again
    [[nodiscard]] bool
    place(std::span<const Vertex> vertices, std::span<Piece> pieces, List& list) {
        for (auto& piece : pieces) {
            if (piece.held == nullptr)
                if (const auto held = chunks_.find(piece.key); held != chunks_.end())
                    piece.held = &held->second;
            if (piece.held == nullptr) {
                const auto place = make_room(piece.count);
                if (place == none)
                    return false;
                auto& chunk = chunks_[piece.key];
                chunk.place = static_cast<uint32_t>(place);
                chunk.count = static_cast<uint32_t>(piece.count);
                by_place_.emplace(place, piece.key);
                piece.held = &chunk;
                copies_.push_back({vertices.subspan(piece.first, piece.count), chunk.place});
            }
            piece.held->used = frame_;
            list.push_back(piece.held);
        }
        return true;
    }

    /// @return what the frame sends, in the order it was placed
    [[nodiscard]] std::span<const Copy> copies() const noexcept { return copies_; }

    /// Writes where each vertex of a list lies.
    ///
    /// @param list the pieces
    /// @param[out] into as many indices as they have vertices
    /// @return the first index not written
    static uint32_t* write_indices(const List& list, uint32_t* into) noexcept {
        for (const auto* chunk : list)
            for (uint32_t at = 0; at < chunk->count; ++at)
                *into++ = chunk->place + at;
        return into;
    }

  private:

    static constexpr std::size_t none = ~std::size_t{};

    struct KeyHash {
        /// @return a digest's own first word, already well spread
        std::size_t operator()(const Key& key) const noexcept {
            return static_cast<std::size_t>(key.first);
        }
    };

    /// @return a word each of whose bits depends on every bit of the value
    static constexpr uint64_t mixed(uint64_t value) noexcept {
        value ^= value >> 30U;
        value *= 0xbf58476d1ce4e5b9U;
        value ^= value >> 27U;
        value *= 0x94d049bb133111ebU;
        return value ^ value >> 31U;
    }

    /// One triangle in 32 begins a piece, by its first corner's place: a
    /// changed triangle sends its whole piece again, and so does a tile that
    /// comes before another than it did.
    static bool begins_piece(const Vertex& vertex) noexcept {
        constexpr uint32_t rare_bits = 59;
        const uint64_t across = std::bit_cast<uint32_t>(vertex.x);
        const uint64_t down = std::bit_cast<uint32_t>(vertex.z);
        const uint64_t up = std::bit_cast<uint32_t>(vertex.height);
        return mixed((across << 32U | down) + up * 0x9e3779b97f4a7c15U) >> rare_bits == 0;
    }

    /// Names a piece by its bytes: eight sums of products run side by side
    /// over the vertices, stirred as they go and mixed into two words.
    static Key digest(std::span<const Vertex> vertices) noexcept {
        constexpr std::size_t lanes = 8;
        constexpr std::size_t stripe = lanes * sizeof(uint64_t);
        constexpr std::size_t block_stripes = 16;
        constexpr std::array<uint64_t, lanes> keys{
            0x9e3779b97f4a7c15U,
            0xbf58476d1ce4e5b9U,
            0x94d049bb133111ebU,
            0xd6e8feb86659fd93U,
            0xa0761d6478bd642fU,
            0xe7037ed1a0b428dbU,
            0x8ebc6af09c88c6e3U,
            0x589965cc75374cc3U
        };
        std::array<uint64_t, lanes> sums = keys;
        const auto add = [&](const std::byte* from) {
            std::array<uint64_t, lanes> words;
            std::memcpy(words.data(), from, stripe);
            for (std::size_t lane = 0; lane < lanes; ++lane) {
                const uint64_t keyed = words[lane] ^ keys[lane];
                sums[lane ^ 1U] += words[lane];
                sums[lane] += (keyed & 0xffffffffU) * (keyed >> 32U);
            }
        };
        const auto stir = [&] {
            for (std::size_t lane = 0; lane < lanes; ++lane) {
                sums[lane] ^= sums[lane] >> 47U;
                sums[lane] = (sums[lane] ^ keys[lane]) * 0x9e3779b1U;
            }
        };
        const auto bytes = std::as_bytes(vertices);
        std::size_t at = 0;
        std::size_t stripes = 0;
        for (; at + stripe <= bytes.size(); at += stripe) {
            add(bytes.data() + at);
            if (++stripes % block_stripes == 0)
                stir();
        }
        std::array<std::byte, stripe> rest{};
        std::memcpy(rest.data(), bytes.data() + at, bytes.size() - at);
        add(rest.data());
        stir();
        Key key{mixed(bytes.size()), mixed(~uint64_t{bytes.size()})};
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            key.first = mixed(key.first ^ sums[lane]) + keys[lane];
            key.second = mixed(key.second + sums[lanes - 1 - lane]) ^ keys[lane];
        }
        return key;
    }

    /// Finds room for a piece after the last one placed, or from the start
    /// again, and gives up what lies there.
    std::size_t make_room(std::size_t count) {
        if (count > capacity_)
            return none;
        bool again = false;
        for (;;) {
            if (next_ + count > capacity_) {
                if (again)
                    return none;
                again = true;
                next_ = 0;
            }
            // Those that reach into the room, the first perhaps from before.
            auto from = by_place_.lower_bound(next_);
            if (from != by_place_.begin()) {
                const auto before = std::prev(from);
                if (before->first + chunks_.at(before->second).count > next_)
                    from = before;
            }
            auto end = from;
            const Chunk* used = nullptr;
            for (; end != by_place_.end() && end->first < next_ + count; ++end)
                if (const auto& chunk = chunks_.at(end->second); chunk.used == frame_)
                    used = &chunk;
            if (used != nullptr) {
                next_ = std::size_t{used->place} + used->count;
                continue;
            }
            for (auto at = from; at != end; ++at)
                chunks_.erase(at->second);
            by_place_.erase(from, end);
            const std::size_t place = next_;
            next_ += count;
            return place;
        }
    }

    std::size_t capacity_{};
    std::size_t next_{};
    uint64_t frame_{1};
    std::unordered_map<Key, Chunk, KeyHash> chunks_{};
    std::map<std::size_t, Key> by_place_{};
    std::vector<Copy> copies_{};
    std::vector<std::vector<std::size_t>> starts_{};
};

} // namespace oa::app::renderer_live_gpu
