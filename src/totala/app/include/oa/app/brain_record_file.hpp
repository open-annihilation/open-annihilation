// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The training-record file. A turn's lines are kept until the turn returns
// and written then, so writing them does not count against the turn's real
// time. The bytes are the same as writing each line as it was recorded.
#pragma once

#include <array>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

/// The record file stops at 1 GiB, the same cap the file has always had.
inline constexpr uint64_t brain_record_byte_cap = uint64_t{1} << 30;

/// The line that ends a record once it has reached brain_record_byte_cap.
inline constexpr std::string_view brain_record_full_line = "{\"kind\":\"full\"}\n";

/// How many seats a record can hold lines for. One per player.
inline constexpr uint8_t brain_record_seat_count = 10;

/// Writes a `--brain-record` file. One turn's lines stay in memory until
/// that turn returns, and a turn keeps at most the bytes still left under
/// the file's cap.
///
/// A line that would pass the cap is left out. The file then ends with
/// brain_record_full_line when that line still fits, and later lines are
/// left out too. The file is brought up to date when flush is called, when
/// that full line is written, and when the stream is closed. It is not
/// brought up to date after each line.
class BrainRecordWriter {
  public:

    /// Binds the file. `cap` is the most bytes the file holds, including the
    /// full line when a line is left out.
    ///
    /// @param out the file, still owned by the caller
    /// @param cap the byte cap, brain_record_byte_cap unless a test names one
    explicit BrainRecordWriter(std::ostream& out, uint64_t cap = brain_record_byte_cap)
        : out_(out), cap_(cap) {}

    BrainRecordWriter(const BrainRecordWriter&) = delete;
    BrainRecordWriter& operator=(const BrainRecordWriter&) = delete;
    BrainRecordWriter(BrainRecordWriter&&) = delete;
    BrainRecordWriter& operator=(BrainRecordWriter&&) = delete;

    /// Writes one line now. A missing newline is added. An empty line is
    /// left out.
    ///
    /// @param line the line, with or without its newline
    /// @return true only when this line is the one that fills the file
    bool write_line(std::string line) {
        if (stopped_ || line.empty())
            return false;
        if (line.back() != '\n')
            line.push_back('\n');
        const uint64_t bytes = static_cast<uint64_t>(line.size());
        if (!room_for(written_, bytes))
            return note_full(false);
        write_raw(line);
        written_ += bytes;
        return false;
    }

    /// Starts keeping lines for one seat's turn. A player outside the ten
    /// seats is ignored.
    ///
    /// @param player the engine's player index, 0 to 9
    void begin_turn(uint8_t player) {
        if (player >= brain_record_seat_count)
            return;
        open_[player] = true;
        open_seat_ = player;
    }

    /// Keeps one line for the turn that is open. When no turn is open, the
    /// line is written as write_line writes it. A line past the cap is left
    /// out, and it is not stored.
    ///
    /// @param line the line, with or without its newline
    /// @return true only when this line is the one that fills the file
    bool take_line(std::string line) {
        if (open_seat_ < brain_record_seat_count && open_[open_seat_])
            return hold(std::move(line));
        return write_line(std::move(line));
    }

    /// Writes the lines the seat kept, in the order they were recorded, and
    /// forgets them. Brings the file up to date when the file filled during
    /// the turn.
    ///
    /// @param player the engine's player index, 0 to 9
    void end_turn(uint8_t player) {
        if (player >= brain_record_seat_count)
            return;
        if (!open_[player] && holds_[player].empty())
            return;
        write_raw(holds_[player]);
        written_ += static_cast<uint64_t>(holds_[player].size());
        const uint64_t released = static_cast<uint64_t>(holds_[player].size());
        if (held_bytes_ >= released)
            held_bytes_ -= released;
        else
            held_bytes_ = 0;
        holds_[player].clear();
        open_[player] = false;
        if (open_seat_ == player)
            open_seat_ = brain_record_seat_count;
        if (full_pending_) {
            full_pending_ = false;
            out_.flush();
        }
    }

    /// Writes every seat's kept lines, in player-index order.
    void release_all() {
        for (uint8_t player = 0; player < brain_record_seat_count; ++player)
            end_turn(player);
    }

    /// Brings the file up to date. The end of a match and closing the file
    /// both do this.
    void flush() { out_.flush(); }

    /// Forgets the count after the stream has been closed. Writes nothing.
    void reset() noexcept {
        written_ = 0;
        held_bytes_ = 0;
        stopped_ = false;
        full_pending_ = false;
        open_seat_ = brain_record_seat_count;
        open_.fill(false);
        for (std::string& held : holds_)
            held.clear();
    }

    /// @return true once a line has been left out for the cap
    [[nodiscard]] bool stopped() const noexcept { return stopped_; }

    /// @return bytes already given to the stream
    [[nodiscard]] uint64_t bytes_written() const noexcept { return written_; }

    /// @return bytes a turn is still keeping
    [[nodiscard]] uint64_t held_bytes() const noexcept { return held_bytes_; }

    /// @param player the engine's player index
    /// @return true while that seat's turn is keeping lines
    [[nodiscard]] bool turn_open(uint8_t player) const noexcept {
        return player < brain_record_seat_count && open_[player];
    }

  private:

    /// The same refusal as the record file has always used: the line itself
    /// must fit, and the full line must still fit after it.
    ///
    /// @param used bytes already written or kept
    /// @param bytes the line's bytes, including its newline
    /// @return true when the line can be kept
    [[nodiscard]] bool room_for(uint64_t used, uint64_t bytes) const noexcept {
        const uint64_t full_bytes = static_cast<uint64_t>(brain_record_full_line.size());
        if (bytes > cap_)
            return false;
        if (used > cap_ - bytes)
            return false;
        if (used + bytes + full_bytes > cap_)
            return false;
        return true;
    }

    /// Ends the file. The full line is written when it fits. A turn keeps
    /// that line until the turn returns, and the file is brought up to date
    /// then. A line outside a turn brings the file up to date now.
    ///
    /// @param holding true when the open turn keeps the full line
    /// @return true when the file was not already full
    bool note_full(bool holding) {
        if (stopped_)
            return false;
        stopped_ = true;
        const uint64_t full_bytes = static_cast<uint64_t>(brain_record_full_line.size());
        const uint64_t used = holding ? written_ + held_bytes_ : written_;
        if (full_bytes <= cap_ && used <= cap_ - full_bytes) {
            if (holding) {
                holds_[open_seat_].append(brain_record_full_line);
                held_bytes_ += full_bytes;
            } else {
                write_raw(brain_record_full_line);
                written_ += full_bytes;
            }
        }
        if (holding)
            full_pending_ = true;
        else
            out_.flush();
        return true;
    }

    /// Keeps one line on the open turn. The line is not stored when it
    /// would pass the cap.
    ///
    /// @param line the line, with or without its newline
    /// @return true only when this line is the one that fills the file
    bool hold(std::string line) {
        if (stopped_ || line.empty())
            return false;
        if (line.back() != '\n')
            line.push_back('\n');
        const uint64_t bytes = static_cast<uint64_t>(line.size());
        const uint64_t used = written_ + held_bytes_;
        if (!room_for(used, bytes))
            return note_full(true);
        holds_[open_seat_].append(line);
        held_bytes_ += bytes;
        return false;
    }

    /// Writes in pieces of at most 1 MiB, so a 32-bit stream size can take
    /// a long line.
    ///
    /// @param text the bytes
    void write_raw(std::string_view text) {
        std::size_t done = 0;
        while (done < text.size()) {
            const std::size_t room = text.size() - done;
            const std::size_t step = room > (std::size_t{1} << 20) ? (std::size_t{1} << 20) : room;
            out_.write(text.data() + done, static_cast<std::streamsize>(step));
            done += step;
        }
    }

    std::ostream& out_;
    uint64_t cap_;
    uint64_t written_{};
    uint64_t held_bytes_{};
    bool stopped_{};
    bool full_pending_{};
    uint8_t open_seat_{brain_record_seat_count};
    std::array<bool, brain_record_seat_count> open_{};
    std::array<std::string, brain_record_seat_count> holds_{};
};

} // namespace oa::app
