// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The statistics panel's text in the interface's small type: a capital stands
// one row under its row's top and inside the row, at each scale and place,
// and the ink keeps to the width the panel is laid out with.
#include "oa/app/shell/frame_stats_text.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

namespace {

namespace panel = oa::app::frame_stats_panel;
namespace text_font = oa::platform::text_font;

/// The columns and rows of the pixels a text covered at least half.
struct Inked {
    std::vector<int32_t> columns{};
    std::vector<int32_t> rows{};

    /// Returns the ink's first column.
    [[nodiscard]] int32_t left() const { return std::ranges::min(columns); }

    /// Returns the ink's last column.
    [[nodiscard]] int32_t right() const { return std::ranges::max(columns); }

    /// Returns the ink's first row.
    [[nodiscard]] int32_t top() const { return std::ranges::min(rows); }

    /// Returns the ink's last row.
    [[nodiscard]] int32_t bottom() const { return std::ranges::max(rows); }
};

/// Writes a text, which has ink, and returns where the ink lies.
Inked written(
    const panel::PanelText& type, int32_t x, int32_t y, std::string_view text, int scale
) {
    Inked inked;
    type.write(
        x, y, text, scale, {&inked, [](void* context, int32_t column, int32_t row, uint8_t alpha) {
                                if (alpha < 128)
                                    return;
                                static_cast<Inked*>(context)->columns.push_back(column);
                                static_cast<Inked*>(context)->rows.push_back(row);
                            }}
    );
    OA_CHECK(!inked.columns.empty());
    if (inked.columns.empty())
        return {{0}, {0}};
    return inked;
}

} // namespace

/// Runs the checks.
///
/// @return 0 when every check holds
int main() {
    const auto fonts = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(fonts != nullptr);
    if (!fonts)
        return oa::test::check_exit_status();
    const panel::PanelText type(*fonts);
    const auto widths = type.widths();

    const auto capital = written(type, 0, 0, "H", 1);
    OA_CHECK(capital.top() == 1);
    OA_CHECK(capital.bottom() < panel::kInterfaceRowHeight);
    const auto moved = written(type, 300, 40, "H", 1);
    OA_CHECK(moved.left() == capital.left() + 300 && moved.top() == capital.top() + 40);

    constexpr std::string_view words = "Kingdoms 60.00";
    const int width = widths.width(widths.context, words);
    OA_CHECK(width > widths.width(widths.context, "Kingdoms"));
    for (const int scale : {1, 2, 3}) {
        const auto line = written(type, 10, 0, words, scale);
        OA_CHECK(line.left() >= 10 && line.right() < 10 + width * scale);
        // The line fills its width but for the last character's own space.
        OA_CHECK(line.right() >= 10 + (width - 3) * scale);
        OA_CHECK(line.bottom() < panel::kInterfaceRowHeight * scale);
    }
    return oa::test::check_exit_status();
}
