// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/save_notes.hpp"

#include "oa/data/saves/content_record.hpp"
#include "oa/ui/brain_picker/prompts.hpp"
#include "oa/ui/library/content_question.hpp"

#include <algorithm>
#include <fstream>
#include <vector>

namespace oa::app::content {
namespace fs = std::filesystem;
namespace saves = oa::data::saves;

/// Reads a note file. A missing file is a file from before the note.
///
/// @param path the note
/// @return its text, or empty when it cannot be read
std::string read_note(const fs::path& path) {
    std::ifstream in(path);
    if (!in)
        return {};
    std::string text;
    text.reserve(512);
    std::string line;
    while (text.size() < 65536 && std::getline(in, line)) {
        text += line;
        text += '\n';
    }
    return text;
}

/// The note beside a save or a recording.
///
/// @param path the save or the recording
/// @return the note's path
fs::path beside(const fs::path& path) {
    fs::path note = path;
    note += saves::content_note_suffix;
    return note;
}

/// Writes a note. A failure leaves no note, and the recording or film still stands.
///
/// @param path the note
/// @param text the note's text
void write_note(const fs::path& path, const std::string& text) {
    if (text.empty())
        return;
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return;
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::optional<ui::kit::Question> missing_brain_question(
    std::span<const data::brain_library::Seat> seats,
    const data::brain_library::Listing& listing,
    std::span<const int32_t> failed
) {
    std::vector<ui::brain_picker::MissingBrain> missing;
    for (const auto& seat : seats) {
        const bool stopped = std::ranges::find(failed, seat.place) != failed.end();
        if (!seat.brain.empty() && (stopped || !data::brain_library::find(listing, seat.brain)))
            missing.push_back(
                {seat.name.empty() ? seat.brain : seat.name, seat.version, seat.place, stopped}
            );
    }
    if (missing.empty())
        return std::nullopt;
    return ui::brain_picker::load_built_in_question(missing, ui::library::question_words());
}

} // namespace oa::app::content
