// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Crusades' turn movie, war replays and end-of-war screen: reading a
// replay's files, the small territory map, the timed items and what each
// frame draws, and the three screens as War Room dialogues.

#include "oa/boneyards/kingdoms_crusades_movies.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

namespace oa::boneyards::kingdoms_crusades_movies {

namespace {

using kingdoms_crusades::CrusadesData;
using kingdoms_crusades::DarienMap;
using kingdoms_crusades::IndexedPicture;
using kingdoms_crusades::Owner;
using kingdoms_crusades::Territory;
using oa::formats::gui::Widget;
namespace ops = oa::kingdoms::ui::gui::toolkit_ops;
namespace parts = oa::kingdoms::ui::gui::panel;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

constexpr int32_t kScreenWidth = 640;
constexpr int32_t kScreenHeight = 480;
/// Pixels of a label that stay on the screen when it has no panel.
constexpr int32_t kLabelMargin = 5;
constexpr uint16_t kClear = shown::dialogue_clear_sample;

/// Size of the replay viewer's map and of the turn movie's.
constexpr std::string_view kMovieScreen = "bymetamovie";
constexpr std::string_view kViewerScreen = "bymovieviewerdialogue";
constexpr int32_t kViewerMapWidth = 367;
constexpr int32_t kViewerMapHeight = 240;
constexpr int32_t kViewerPageFrames = 3;
constexpr int32_t kDownloadHeight = 22;
constexpr uint64_t kDownloadTimeoutMs = 10000;
constexpr int32_t kTurnMapWidth = 492;
constexpr int32_t kTurnMapHeight = 319;

/// The veil's cells over the turn movie's map.
constexpr int32_t kVeilColumns = 31;
constexpr int32_t kVeilRows = 20;
constexpr int32_t kVeilCell = 16;

/// The palette index a shield picture leaves see-through.
constexpr uint8_t kShieldClearIndex = 0xf6;
/// Columns and rows of the pieces a shield is cut into.
constexpr int32_t kShieldCuts[4] = {128, 144, 128, 256};

/// Truncates toward zero, as the screens' conversions do. Every value the
/// screens convert, a place, size, opacity or count, lies well inside the
/// range of a 32-bit integer.
int32_t chop(double value) noexcept {
    return static_cast<int32_t>(value);
}

/// A whole number read without its sign, as the screens store their counts.
float unsigned_float(int32_t value) noexcept {
    return static_cast<float>(static_cast<double>(static_cast<uint32_t>(value)));
}

/// Moves a place by a step, kept from -500 to 900.
float moved(float place, float step) noexcept {
    const double next = static_cast<double>(step) + static_cast<double>(place);
    return static_cast<float>(step > 0.0f ? std::min(next, 900.0) : std::max(next, -500.0));
}

// ----------------------------------------------------------------------------
// Reading a replay file.

/// The movie file's bytes, read as its reader reads them: a scanner that
/// notes when it looked past the end.
struct Scanner {
    std::span<const uint8_t> bytes;
    std::size_t at{};
    bool ended{};

    bool peek(char* c) {
        if (at >= bytes.size()) {
            ended = true;
            return false;
        }
        *c = static_cast<char>(bytes[at]);
        return true;
    }

    static bool space(char c) noexcept {
        return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
    }

    /// Skips white space; false when the bytes ended first.
    bool skip_space() {
        char c{};
        while (peek(&c)) {
            if (!space(c))
                return true;
            ++at;
        }
        return false;
    }

    static int digit(char c, int base) noexcept {
        int value = 99;
        if (c >= '0' && c <= '9')
            value = c - '0';
        else if (c >= 'a' && c <= 'f')
            value = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            value = c - 'A' + 10;
        return value < base ? value : -1;
    }

    /// Reads a number; 1 read, 0 no number there, -1 the bytes ended first.
    int number(int base, uint32_t* out) {
        if (!skip_space())
            return -1;
        char c{};
        bool negative = false;
        if (peek(&c) && (c == '+' || c == '-')) {
            negative = c == '-';
            ++at;
        }
        if (base == 16 && peek(&c) && c == '0' && at + 1 < bytes.size() &&
            (bytes[at + 1] == 'x' || bytes[at + 1] == 'X') && at + 2 < bytes.size() &&
            digit(static_cast<char>(bytes[at + 2]), 16) >= 0)
            at += 2;
        uint32_t value = 0;
        bool any = false;
        while (peek(&c)) {
            const int d = digit(c, base);
            if (d < 0)
                break;
            value = value * static_cast<uint32_t>(base) + static_cast<uint32_t>(d);
            any = true;
            ++at;
        }
        if (!any)
            return 0;
        *out = negative ? 0u - value : value;
        return 1;
    }

    /// Reads a word; 1 read, -1 the bytes ended first.
    int word(std::string* out) {
        if (!skip_space())
            return -1;
        out->clear();
        char c{};
        while (peek(&c) && !space(c)) {
            out->push_back(c);
            ++at;
        }
        return 1;
    }

    /// Reads one byte as it stands; false when none is left.
    bool byte(char* out) {
        if (at >= bytes.size()) {
            ended = true;
            return false;
        }
        *out = static_cast<char>(bytes[at++]);
        return true;
    }
};

/// The owner a letter names; another letter keeps the owner given.
Owner letter_owner(char letter, Owner kept) noexcept {
    if (letter == 'C')
        return Owner::contested;
    if (letter == 'H')
        return Owner::honor;
    if (letter == 'T')
        return Owner::terror;
    return kept;
}

/// Reads one change: frame, territory, owner word and an unread number.
/// Returns the fields read, or -1 when the bytes ended before the first.
int scan_change(Scanner& in, uint32_t* frame, uint32_t* terr_id, std::string* owner) {
    if (const int got = in.number(16, frame); got <= 0)
        return got;
    if (in.number(10, terr_id) <= 0)
        return 1;
    if (in.word(owner) != 1)
        return 2;
    uint32_t unread = 0;
    if (in.number(10, &unread) <= 0)
        return 3;
    return 4;
}

// ----------------------------------------------------------------------------
// The panel.

void set_caption(
    Widget& panel,
    std::string_view name,
    const std::string& text,
    std::optional<int32_t> alignment = {}
) {
    Widget* control = parts::find(panel, name);
    if (control == nullptr)
        return;
    // Movie labels use the first face even when no face is selected.
    const auto state = control->state;
    control->state = std::max(state, 0);
    parts::caption(*control, text, alignment);
    control->state = state;
}

bool read_file(const char* path, std::vector<uint8_t>* bytes) {
    std::ifstream file(oa::platform::path_from_utf8(path), std::ios::binary);
    char byte{};
    while (file.get(byte))
        bytes->push_back(static_cast<uint8_t>(byte));
    return file.eof() && !file.bad();
}

/// One of a panel's four map pieces: where it stands and its size.
struct MapPiece {
    std::string control{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// The panel's four map pieces, LargeMap0 to LargeMap3.
std::vector<MapPiece> map_pieces(Widget& panel) {
    std::vector<MapPiece> pieces;
    for (int index = 0; index < 4; ++index) {
        const std::string name = "LargeMap" + std::to_string(index);
        const Widget* control = parts::find(panel, name);
        if (control == nullptr)
            return {};
        pieces.push_back(MapPiece{name, control->x, control->y, control->width, control->height});
    }
    return pieces;
}

// ----------------------------------------------------------------------------
// The timed items of the turn movie and the end-of-war screen.

/// One timed item: when it acts, what it is, its number, its territories,
/// its nine values and its words.
struct MovieItem {
    int32_t at{};
    int32_t kind{};
    int32_t value{};
    std::array<int32_t, 9> ids{};
    std::array<float, 9> values{};
    const char* text{};
};

enum ItemKind : int32_t {
    item_line = 0,
    item_pointer = 1,
    item_flash = 2,
    item_flash_width = 3,
    item_map = 4,
    item_territories = 5,
    item_fade = 7,
    item_veil = 8,
    item_shield = 9,
    item_shield_change = 10,
    item_close = 11,
};

// The war's opening, in the order its items were added.
constexpr MovieItem kTurnMovie[] = {
    {0, 1, 0, {}, {}, nullptr},
    {0, 7, 1, {}, {}, nullptr},
    {10, 7, 2, {}, {}, nullptr},
    {10, 4, 1, {}, {}, nullptr},
    {10, 9, -1, {}, {20, 187, 0, 0, 255, -20.5f, 15, 400, 36}, nullptr},
    {10, 0, 0, {}, {1, 20, 187, 89, 0, 0.4f, 60}, "Peace"},
    {70, 9, -1, {}, {20, 187, 0, 0.4f, 0, 10.1f, 30, 400, 36}, nullptr},
    {50, 9, -1, {}, {40, 18, 0, 0, 255, -20.5f, 15, 250, 36}, nullptr},
    {50, 0, 0, {}, {2, 40, 18, 70, 0, 0, 0}, "Not Today"},
    {100, 9, -1, {}, {40, 18, 0, 0, 20, 20.5f, 20, 250, 36}, nullptr},
    {60, 9, -1, {}, {80, 57, 0, 0, 255, -10.2f, 25, 300, 36}, nullptr},
    {60, 0, 0, {}, {3, 80, 57, 90, 0, 0, 0}, "Not in Darien"},
    {110, 9, -1, {}, {80, 57, 0, 0, 0, 20.5f, 41, 150, 36}, nullptr},
    {149, 0, 0, {}, {3, 240, 57, 42, -4.7f, 0, 0}, "Darien"},
    {190, 9, -1, {}, {180, 57, 0, 0, 255, -10.2f, 25, 250, 36}, nullptr},
    {190, 0, 0, {}, {3, 40, 57, 80, 0, 0, 0}, "Darien is at War"},
    {250, 9, -1, {}, {40, 57, 0, 0, 0, 20.5f, 21, 400, 36}, nullptr},
    {230, 9, -1, {}, {0, 5, 0, 0, 255, -10.2f, 25, 640, 36}, nullptr},
    {230, 0, 0, {}, {1, 20, 5, 70, -0.2f, 0, 0}, "The Battle Lines are Drawn"},
    {260, 9, -1, {}, {0, 5, 0, 0, 0, 6, 40, 640, 36}, nullptr},
    {290, 0, 0, {}, {2, 50, 410, 48, 0, 0, 0}, "Sir, News from the East..."},
    {290, 9, -1, {}, {50, 410, 0, 0, 255, -15.2f, 20, 600, 40}, nullptr},
    {320, 9, -1, {}, {50, 410, 0, 0, 0, 20.5f, 19, 600, 40}, nullptr},
    {350, 0, 0, {}, {3, 250, 425, 60, -0.2f, 0, 0}, "The Dead Walk"},
    {350, 9, -1, {}, {250, 425, -0.2f, 0, 255, -15.2f, 20, 350, 35}, nullptr},
    {390, 9, -1, {}, {240, 425, -0.2f, 0, 0, 20.5f, 21, 350, 35}, nullptr},
    {410, 9, -1, {}, {10, 415, 0.2f, 0, 255, -15.2f, 20, 620, 40}, nullptr},
    {410, 0, 0, {}, {2, 20, 415, 60, 0.2f, 0, 0}, "My Lord, they are Coming"},
    {450, 9, -1, {}, {10, 415, 0.2f, 0, 0, 20.5f, 21, 620, 40}, nullptr},
    {550, 9, -1, {}, {100, 425, -0.3f, 0, 255, -15.2f, 20, 550, 40}, nullptr},
    {550, 0, 0, {}, {1, 30, 425, 59, -0.3f, 0, 0}, "They are Here"},
    {590, 9, -1, {}, {100, 425, -0.3f, 0, 0, 20.5f, 21, 550, 40}, nullptr},
    {590, 0, 0, {}, {3, 40, 10, 79, 0, 0, 0}, "The end will come..."},
    {590, 9, -1, {}, {40, 10, 0, 0, 255, -15.2f, 20, 600, 35}, nullptr},
    {650, 9, -1, {}, {40, 10, 0, 0, 0, 20.5f, 20, 600, 35}, nullptr},
    {600, 0, 0, {}, {2, 80, 50, 79, 0, 0, 0}, "Choose your side wisely"},
    {600, 9, -1, {}, {80, 50, 0, 0, 255, -15.2f, 20, 630, 36}, nullptr},
    {660, 9, -1, {}, {80, 50, 0, 0, 0, 20.5f, 20, 630, 36}, nullptr},
    {381, 2, 0, {}, {}, nullptr},
    {400, 3, 35, {}, {}, nullptr},
    {441, 2, 0, {}, {}, nullptr},
    {460, 3, 45, {}, {}, nullptr},
    {501, 2, 0, {}, {}, nullptr},
    {520, 3, 55, {}, {}, nullptr},
    {551, 2, 0, {}, {}, nullptr},
    {120, 8, 2, {}, {}, nullptr},
    {300, 8, 0, {}, {}, nullptr},
    {650, 8, 3, {}, {}, nullptr},
    {730, 8, 0, {}, {}, nullptr},
    {380, 5, 2, {4374, 4373, 4375, 4376, 4376, 4366, 4284, 4187, 4360}, {}, nullptr},
    {380, 5, 2, {4199, 4189, 4401, 4201, 4361, 4196, 4185, 4202, 4392}, {}, nullptr},
    {380, 5, 2, {4389, 4204, 4197, 4220, 4221, 4190, 4207, 4208, 4407}, {}, nullptr},
    {380, 5, 2, {4203, 4209, 4214, 4195, 4397, 4270, 4312, 4300, 4188}, {}, nullptr},
    {380, 5, 2, {4299, 4298, 4289, 4286, 4285, 4280, 4279, 4278, 4277}, {}, nullptr},
    {380, 5, 2, {4256, 4410, 4257, 4281, 4252, 4288, 4259, 4295, 4365}, {}, nullptr},
    {380, 5, 2, {4276, 4275, 4271, 4297, 4255, 4254, 4205}, {}, nullptr},
    {380, 5, 0, {4371, 4372, 4342, 4352, 4353, 4402, 4409, 4193, 4194}, {}, nullptr},
    {380, 5, 0, {4198, 4210, 4390, 4212, 4213, 4215, 4391, 4219, 4222}, {}, nullptr},
    {380, 5, 0, {4246}, {}, nullptr},
    {440, 5, 2, {4371, 4372, 4342, 4352, 4353, 4402, 4409, 4193, 4194}, {}, nullptr},
    {440, 5, 2, {4198, 4210, 4390, 4212, 4213, 4215, 4391, 4219, 4222}, {}, nullptr},
    {440, 5, 2, {4246, 4382, 4381, 4211, 4229, 4383, 4216, 4384, 4242}, {}, nullptr},
    {440, 5, 2, {4235, 4230, 4186, 4390, 4210, 4212, 4228, 4231, 4237}, {}, nullptr},
    {440, 5, 2, {4243, 4244, 4232, 4227, 4206, 4244, 4243, 4249, 4236}, {}, nullptr},
    {440, 5, 2, {4191, 4233, 4226, 4218, 4217, 4239, 4238, 4247, 4200}, {}, nullptr},
    {440, 5, 2, {4219, 4221, 4222, 4223, 4224, 4241, 4240, 4251, 4225}, {}, nullptr},
    {440, 5, 2, {4192, 4250, 4245, 4248, 4234}, {}, nullptr},
    {440, 5, 0, {4362, 4358, 4313, 4406, 4316, 4351, 4351, 4326, 4354}, {}, nullptr},
    {440, 5, 0, {4380, 4363}, {}, nullptr},
    {500, 5, 2, {4362, 4358, 4313, 4406, 4316, 4351, 4351, 4326, 4354}, {}, nullptr},
    {500, 5, 2, {4380, 4363, 4385, 4145, 4404, 4344, 4330}, {}, nullptr},
    {500, 5, 2, {4355, 4328, 4327, 4387, 4325, 4324, 4378, 4377, 4101}, {}, nullptr},
    {500, 5, 2, {4359, 4320, 4336, 4335, 4137, 4319, 4318, 4337, 4367}, {}, nullptr},
    {500, 5, 2, {4339, 4333, 4368, 4332, 4334, 4338, 4331, 4329, 4343}, {}, nullptr},
    {500, 5, 2, {4369, 4317, 4345, 4348, 4347, 4370, 4340, 4393, 4315}, {}, nullptr},
    {500, 5, 2, {4341, 4314, 4350, 4349, 4386, 4356, 4323, 4357, 4321}, {}, nullptr},
    {500, 5, 2, {4322, 4379, 4346, 4388}, {}, nullptr},
    {500, 5, 0, {4385, 4145, 4144, 4129, 4404, 4355, 4328, 4327, 4387}, {}, nullptr},
    {500, 5, 0, {4378, 4377, 4101, 4359, 4320, 4336, 4335, 4137, 4319}, {}, nullptr},
    {500, 5, 0, {4325, 4324}, {}, nullptr},
    {550, 5, 2, {4385, 4145, 4144, 4129, 4404, 4355, 4328, 4327, 4387}, {}, nullptr},
    {550, 5, 2, {4378, 4377, 4101, 4359, 4320, 4336, 4335, 4319, 4324}, {}, nullptr},
    {550, 5, 2, {4325, 4364, 4099, 4139, 4140, 4141, 4142, 4143, 4135}, {}, nullptr},
    {550, 5, 2, {4156}, {}, nullptr},
    {550, 5, 0, {4136, 4138, 4097, 4100, 4102, 4105, 4104, 4158, 4103}, {}, nullptr},
    {550, 5, 0, {4130, 4145, 4146, 4132}, {}, nullptr},
    {700, 9, -1, {}, {20, 150, 0, 0, 255, -25.5f, 10, 600, 36}, nullptr},
    {700, 0, 0, {}, {1, 20, 150, 100, 0, 0, 0}, "Welcome to the"},
    {710, 9, -1, {}, {20, 200, 0, 0, 255, -25.5f, 10, 600, 36}, nullptr},
    {710, 0, 0, {}, {2, 155, 200, 100, 0, 0, 0}, "Darien Crusades"},
    {730, 1, 1, {}, {}, nullptr},
    {731, 11, 0, {}, {}, nullptr},
};

// The end of a war Terror won, in the order its items were added.
constexpr MovieItem kTerrorWon[] = {
    {0, 1, 0, {}, {}, nullptr},
    {0, 7, 1, {}, {}, nullptr},
    {10, 7, 2, {}, {}, nullptr},
    {10, 4, 1, {}, {}, nullptr},
    {10, 9, -1, {}, {20, 187, 0, 0, 255, -20.5f, 15, 400, 36}, nullptr},
    {10, 0, 0, {}, {1, 20, 187, 78, 0, 0, 0}, "Silence"},
    {60, 9, -1, {}, {20, 187, 0, 0, 0, 10.1f, 29, 400, 36}, nullptr},
    {90, 9, -1, {}, {20, 187, 0, 0, 255, -20.5f, 15, 500, 36}, nullptr},
    {90, 0, 0, {}, {1, 20, 187, 68, 0, 0.4f, 50}, "The War is Over"},
    {140, 9, -1, {}, {20, 187, 0, 0.4f, 0, 15.1f, 20, 500, 36}, nullptr},
    {160, 9, 0, {}, {270, 180, 0, 0, 0, 7.5f, 100, 0, 0}, nullptr},
    {180, 10, 0, {}, {270, 180, 0, 0, 150, 0, 100, 0, 0}, nullptr},
    {210, 10, 0, {}, {270, 180, 0, 0, 150, -10, 25, 0, 0}, nullptr},
    {190, 9, 1, {}, {280, 190, 0, 0, 0, 10, 120, 0, 0}, nullptr},
    {214, 10, 1, {}, {280, 190, 0, 0, 250, 0, 120, 0, 0}, nullptr},
    {310, 10, 1, {}, {280, 190, 0, 0, 250, -10, 25, 0, 0}, nullptr},
    {170, 9, -1, {}, {40, 38, 0, 0, 255, -20.5f, 15, 600, 36}, nullptr},
    {170, 0, 0, {}, {2, 40, 38, 68, 0, 0, 0}, "The Order of Honor"},
    {220, 9, -1, {}, {40, 38, 0, 0, 20, 20.5f, 20, 600, 36}, nullptr},
    {190, 9, -1, {}, {80, 77, 0, 0, 255, -10.2f, 25, 600, 36}, nullptr},
    {190, 0, 0, {}, {3, 80, 77, 78, 0, 0, 0}, "Lies in Ruins!"},
    {240, 9, -1, {}, {80, 77, 0, 0, 0, 20.5f, 30, 600, 36}, nullptr},
    {260, 9, -1, {}, {40, 18, 0, 0, 255, -20.5f, 15, 600, 36}, nullptr},
    {260, 0, 0, {}, {2, 40, 18, 73, 0, 0, 0}, "The Council of Terror"},
    {315, 9, -1, {}, {40, 18, 0, 0, 20, 20.5f, 20, 600, 36}, nullptr},
    {270, 9, -1, {}, {120, 65, 0, 0, 255, -10.2f, 25, 600, 36}, nullptr},
    {270, 0, 0, {}, {3, 120, 65, 88, 0, 0, 0}, "Reigns Supreme"},
    {320, 9, -1, {}, {120, 65, 0, 0, 0, 20.5f, 41, 600, 36}, nullptr},
    {345, 11, 0, {}, {}, nullptr},
};

// The end of a war Honor won, in the order its items were added.
constexpr MovieItem kHonorWon[] = {
    {0, 1, 0, {}, {}, nullptr},
    {0, 7, 1, {}, {}, nullptr},
    {10, 7, 2, {}, {}, nullptr},
    {10, 4, 1, {}, {}, nullptr},
    {10, 9, -1, {}, {20, 187, 0, 0, 255, -20.5f, 15, 400, 36}, nullptr},
    {10, 0, 0, {}, {1, 20, 187, 78, 0, 0, 0}, "Silence"},
    {60, 9, -1, {}, {20, 187, 0, 0, 0, 10.1f, 29, 400, 36}, nullptr},
    {90, 9, -1, {}, {20, 187, 0, 0, 255, -20.5f, 15, 500, 36}, nullptr},
    {90, 0, 0, {}, {1, 20, 187, 68, 0, 0.4f, 50}, "The War is Over"},
    {140, 9, -1, {}, {20, 187, 0, 0.4f, 0, 15.1f, 20, 500, 36}, nullptr},
    {160, 9, 1, {}, {280, 190, 0, 0, 0, 7.5f, 100, 0, 0}, nullptr},
    {180, 10, 1, {}, {280, 190, 0, 0, 150, 0, 100, 0, 0}, nullptr},
    {210, 10, 1, {}, {280, 190, 0, 0, 150, -10, 25, 0, 0}, nullptr},
    {190, 9, 0, {}, {270, 180, 0, 0, 0, 10, 120, 0, 0}, nullptr},
    {214, 10, 0, {}, {270, 180, 0, 0, 250, 0, 120, 0, 0}, nullptr},
    {310, 10, 0, {}, {270, 180, 0, 0, 250, -10, 25, 0, 0}, nullptr},
    {170, 9, -1, {}, {40, 38, 0, 0, 255, -20.5f, 15, 600, 36}, nullptr},
    {170, 0, 0, {}, {2, 40, 38, 68, 0, 0, 0}, "The Council of Terror"},
    {220, 9, -1, {}, {40, 38, 0, 0, 20, 20.5f, 20, 600, 36}, nullptr},
    {190, 9, -1, {}, {80, 77, 0, 0, 255, -10.2f, 25, 600, 36}, nullptr},
    {190, 0, 0, {}, {3, 80, 77, 78, 0, 0, 0}, "Has been Crushed!"},
    {240, 9, -1, {}, {80, 77, 0, 0, 0, 20.5f, 30, 600, 36}, nullptr},
    {260, 9, -1, {}, {40, 18, 0, 0, 255, -20.5f, 15, 600, 36}, nullptr},
    {260, 0, 0, {}, {2, 40, 18, 73, 0, 0, 0}, "The Order of Honor"},
    {315, 9, -1, {}, {40, 18, 0, 0, 20, 20.5f, 20, 600, 36}, nullptr},
    {270, 9, -1, {}, {120, 65, 0, 0, 255, -10.2f, 25, 600, 36}, nullptr},
    {270, 0, 0, {}, {3, 120, 65, 88, 0, 0, 0}, "Reigns Supreme"},
    {320, 9, -1, {}, {120, 65, 0, 0, 0, 20.5f, 41, 600, 36}, nullptr},
    {345, 11, 0, {}, {}, nullptr},
};
/// Territories the turn movie starts in Terror's hands.
constexpr int32_t kTurnTerror[] = {
    4262, 4269, 4310, 4266, 4305, 4306, 4268, 4292, 4294, 4396, 4274, 4296, 4261, 4301, 4311, 4307,
    4303, 4309, 4302, 4308, 4304, 4267, 4265, 4272, 4258, 4260, 4296, 4260, 4395, 4258, 4264, 4272,
    4265, 4263, 4264, 4293, 4395, 4290, 4291, 4273, 4287, 4394, 4253, 4282, 4283, 4408,
};

/// Territories the turn movie starts contested; every other starts Honor's.
constexpr int32_t kTurnContested[] = {
    4312, 4270, 4397, 4300, 4271, 4299, 4298, 4289, 4286, 4285, 4284, 4280, 4279,
    4278, 4277, 4276, 4275, 4256, 4410, 4257, 4281, 4252, 4288, 4259, 4295, 4297,
};

// ----------------------------------------------------------------------------
// Drawing requests into pictures.

/// A screen-sized picture with an opacity for each sample.
struct Layer {
    std::vector<uint16_t> samples;
    std::vector<uint8_t> alpha;

    void clear() {
        samples.assign(static_cast<std::size_t>(kScreenWidth * kScreenHeight), kClear);
        alpha.assign(static_cast<std::size_t>(kScreenWidth * kScreenHeight), 0);
    }

    /// Lays a colour of an opacity over one sample.
    void blend(int32_t x, int32_t y, uint16_t colour, int32_t opacity) {
        if (static_cast<uint32_t>(x) >= static_cast<uint32_t>(kScreenWidth) ||
            static_cast<uint32_t>(y) >= static_cast<uint32_t>(kScreenHeight) || opacity <= 0)
            return;
        const std::size_t at =
            static_cast<std::size_t>(y) * static_cast<std::size_t>(kScreenWidth) +
            static_cast<std::size_t>(x);
        // Opacity is at most 255, so the sum stays a byte; a full opacity or
        // a clear sample below keeps the colour as it is.
        const int32_t below = alpha[at];
        const int32_t kept = below * (255 - opacity) / 255;
        const int32_t total = opacity + kept;
        const auto channel = [&](int shift) {
            const int32_t top = (colour >> shift) & 31;
            const int32_t under = (samples[at] >> shift) & 31;
            return ((top * opacity + under * kept) / total) & 31;
        };
        samples[at] =
            static_cast<uint16_t>(0x8000 | (channel(10) << 10) | (channel(5) << 5) | channel(0));
        alpha[at] = static_cast<uint8_t>(total);
    }
};

/// The pictures the drawing requests name: the shields as cut, by record.
struct Pictures {
    const std::vector<uint16_t>* shields[2]{};
    int32_t shield_width[2]{};
    int32_t shield_height[2]{};
    std::vector<int32_t> shield_of_record{};

    /// The sample of a picture at a place; kClear when it shows nothing.
    uint16_t sample(int32_t picture, float u, float v) const {
        if (picture == movie_picture_black)
            return 0x8000;
        if (picture == movie_picture_red)
            return 0xfc00;
        const int32_t index = picture - movie_picture_shield;
        if (index < 0)
            return kClear;
        const std::size_t record = static_cast<std::size_t>(index / 4);
        const int32_t piece = index % 4;
        if (record >= shield_of_record.size())
            return kClear;
        // Only a shield's records draw its pieces: 0 Honor's, 1 Terror's.
        const int32_t which = shield_of_record[record];
        const int32_t left = (piece % 2 == 0) ? 0 : kShieldCuts[0];
        const int32_t right = (piece % 2 == 0) ? kShieldCuts[0] : kShieldCuts[1];
        const int32_t top = piece < 2 ? 0 : kShieldCuts[2];
        const int32_t bottom = piece < 2 ? kShieldCuts[2] : kShieldCuts[3];
        const int32_t column =
            left + std::clamp(chop(u * static_cast<float>(right - left)), 0, right - left - 1);
        const int32_t row =
            top + std::clamp(chop(v * static_cast<float>(bottom - top)), 0, bottom - top - 1);
        if (column >= shield_width[which] || row >= shield_height[which])
            return kClear;
        return (
            *shields[which]
        )[static_cast<std::size_t>(row) * static_cast<std::size_t>(shield_width[which]) +
          static_cast<std::size_t>(column)];
    }
};

/// Draws the requests into a layer: each quad covers the samples whose
/// middles fall inside it, its opacity blending across its two triangles.
void draw_requests(Layer& layer, std::span<const MovieDraw> draws, const Pictures& pictures) {
    int32_t mode = 6;
    for (const MovieDraw& draw : draws) {
        if (draw.kind == MovieDraw::Kind::mode) {
            mode = draw.value;
            continue;
        }
        if (draw.kind == MovieDraw::Kind::state)
            continue;
        const MovieVertex& tl = draw.corners[0];
        const MovieVertex& tr = draw.corners[1];
        const MovieVertex& br = draw.corners[2];
        const MovieVertex& bl = draw.corners[3];
        // A quad of no width or height covers no sample's middle.
        const float width = tr.x - tl.x;
        const float height = bl.y - tl.y;
        const int32_t first_column = static_cast<int32_t>(std::ceil(tl.x - 0.5f));
        const int32_t end_column = static_cast<int32_t>(std::ceil(tr.x - 0.5f));
        const int32_t first_row = static_cast<int32_t>(std::ceil(tl.y - 0.5f));
        const int32_t end_row = static_cast<int32_t>(std::ceil(bl.y - 0.5f));
        const float a0 = static_cast<float>(tl.colour >> 24);
        const float a1 = static_cast<float>(tr.colour >> 24);
        const float a2 = static_cast<float>(br.colour >> 24);
        const float a3 = static_cast<float>(bl.colour >> 24);
        for (int32_t row = std::max(first_row, 0); row < std::min(end_row, kScreenHeight); ++row) {
            const float v = (static_cast<float>(row) + 0.5f - tl.y) / height;
            for (int32_t column = std::max(first_column, 0);
                 column < std::min(end_column, kScreenWidth);
                 ++column) {
                const float u = (static_cast<float>(column) + 0.5f - tl.x) / width;
                const uint16_t colour = pictures.sample(draw.value, u, v);
                if (colour == kClear)
                    continue;
                int32_t opacity = 255;
                if (mode != 4) {
                    const float a = u >= v ? a0 + u * (a1 - a0) + v * (a2 - a1)
                                           : a0 + u * (a2 - a3) + v * (a3 - a0);
                    opacity = std::clamp(chop(a + 0.5f), 0, 255);
                }
                layer.blend(column, row, colour, opacity);
            }
        }
    }
}

MovieVertex corner(float x, float y, uint32_t colour, float u, float v, float rhw) {
    MovieVertex out{};
    out.x = x;
    out.y = y;
    out.rhw = rhw;
    out.colour = colour;
    out.u = u;
    out.v = v;
    return out;
}

MovieDraw quad(
    MovieDraw::Kind kind,
    int32_t picture,
    std::array<float, 4> box,
    std::array<uint32_t, 4> colours,
    bool spread = true
) {
    MovieDraw draw{};
    draw.kind = kind;
    draw.value = picture;
    // A quad that is not spread leaves its picture places and depth at 0.
    const float one = spread ? 1.0f : 0.0f;
    draw.corners[0] = corner(box[0], box[1], colours[0], 0.0f, 0.0f, one);
    draw.corners[1] = corner(box[2], box[1], colours[1], one, 0.0f, one);
    draw.corners[2] = corner(box[2], box[3], colours[2], one, one, one);
    draw.corners[3] = corner(box[0], box[3], colours[3], 0.0f, one, one);
    return draw;
}

MovieDraw request(MovieDraw::Kind kind, int32_t value, int32_t second = 0) {
    MovieDraw draw{};
    draw.kind = kind;
    draw.value = value;
    draw.second = second;
    return draw;
}

/// A black box of an opacity, opaque at 255.
void black_box(
    std::vector<MovieDraw>& out, int32_t opacity, int32_t x, int32_t y, int32_t w, int32_t h
) {
    const bool opaque = (opacity & 0xff) == 0xff;
    out.push_back(request(MovieDraw::Kind::mode, opaque ? 4 : 6));
    const uint32_t colour = opaque ? 0xffffffffu : static_cast<uint32_t>(opacity & 0xff) << 24;
    out.push_back(quad(
        MovieDraw::Kind::plain,
        movie_picture_black,
        {static_cast<float>(x),
         static_cast<float>(y),
         static_cast<float>(x + w),
         static_cast<float>(y + h)},
        {colour, colour, colour, colour}
    ));
}

} // namespace

// ----------------------------------------------------------------------------
// Reading a replay file.

MovieFileRead read_movie_file(
    std::span<const uint8_t> bytes, const DarienMap& map, bool first_file, MovieScript* script
) {
    MovieFileRead read{};
    Scanner in{bytes};
    uint32_t frame = 0;
    uint32_t first = 0;
    if (in.number(16, &first) > 0)
        frame = first;
    in.skip_space();
    if (first_file) {
        script->first_frame = static_cast<int32_t>(first);
        script->frame_count = 0;
        script->events.clear();
        script->initial.clear();
        for (const Territory& territory : map.territories)
            script->initial.push_back(territory.owner);
    }
    uint32_t end =
        static_cast<uint32_t>(script->first_frame) + static_cast<uint32_t>(script->frame_count);
    if (!in.ended) {
        char letter = 0;
        for (std::size_t index = 0; index < map.territories.size(); ++index) {
            in.byte(&letter);
            if (first_file && index < script->initial.size())
                script->initial[index] = letter_owner(letter, script->initial[index]);
            if (in.ended)
                break;
        }
    }
    Owner owner = Owner::contested;
    while (!in.ended && frame != 0) {
        uint32_t terr_id = 0;
        std::string word;
        const int got = scan_change(in, &frame, &terr_id, &word);
        if (got < 4) {
            if (got == 0)
                frame = 1;
            break;
        }
        if (frame == 0)
            continue;
        if (kingdoms_crusades::find_territory(map, static_cast<int32_t>(terr_id)) < 0)
            continue;
        if (frame > end)
            end = frame + 1;
        owner = letter_owner(word.empty() ? '\0' : word[0], owner);
        script->events.push_back(
            MovieEvent{static_cast<int32_t>(frame), static_cast<int32_t>(terr_id), owner}
        );
    }
    script->frame_count = static_cast<int32_t>(end - static_cast<uint32_t>(script->first_frame));
    read.more = frame != 0;
    return read;
}

std::string replay_address(std::string_view darien_id, int32_t index) {
    return std::string(darien_id) + std::to_string(index) + ".frd";
}

std::string replay_download_line(int32_t index) {
    constexpr std::string_view place = "{file}";
    std::string line = shown_text("Downloading {file}...");
    if (const auto at = line.find(place); at != std::string::npos)
        line.replace(at, place.size(), "Darien" + std::to_string(index));
    return line;
}

namespace {

/// Gives the viewer's single line for a war with no playable history.
///
/// @return the line in the player's language; valid until the next shown_text
const char* no_replay_line() {
    return shown_text("No replay is available for this war.");
}

void restore_run(std::span<uint8_t> grid, int32_t width, int32_t height, int32_t left, int32_t y) {
    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    int32_t end = left;
    while (end < width && grid[row + static_cast<std::size_t>(end)] == '\n') {
        grid[row + static_cast<std::size_t>(end)] = 1;
        ++end;
    }
    while (end != 0 && left <= end) {
        const int32_t column = end - 1;
        const std::size_t at = static_cast<std::size_t>(column);
        if (y + 1 < height &&
            grid[static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(width) + at] == '\n')
            restore_movie_marks(grid, width, height, column, y + 1);
        end = column;
        if (y != 0 &&
            grid[static_cast<std::size_t>(y - 1) * static_cast<std::size_t>(width) + at] == '\n')
            restore_movie_marks(grid, width, height, column, y - 1);
    }
}

} // namespace

bool restore_movie_marks(
    std::span<uint8_t> grid, int32_t width, int32_t height, int32_t x, int32_t y
) {
    if (grid.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height))
        return false;
    const std::size_t at =
        static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
    if (grid[at] != '\n')
        return false;
    int32_t left = x;
    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    while (left != 0 && grid[row + static_cast<std::size_t>(left - 1)] == '\n')
        --left;
    restore_run(grid, width, height, left, y);
    return true;
}

// ----------------------------------------------------------------------------
// The small map.

std::vector<uint16_t>
shrink_movie_picture(const IndexedPicture& picture, int32_t width, int32_t height) {
    std::vector<uint16_t> out(
        static_cast<std::size_t>(std::max(width, 0)) *
            static_cast<std::size_t>(std::max(height, 0)),
        kClear
    );
    // A picture of no width or height has no block to average: count is 0.
    if (width <= 0 || height <= 0 ||
        picture.pixels.size() <
            static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height))
        return out;
    const uint32_t block_w = static_cast<uint32_t>(picture.width) / static_cast<uint32_t>(width);
    const uint32_t block_h = static_cast<uint32_t>(picture.height) / static_cast<uint32_t>(height);
    const uint32_t count = block_w * block_h;
    if (count == 0)
        return out;
    const float step_x = static_cast<float>(static_cast<double>(picture.width) / width);
    const float step_y = static_cast<float>(static_cast<double>(picture.height) / height);
    uint16_t colours[256];
    for (int index = 0; index < 256; ++index)
        colours[index] = kingdoms_crusades::picture_colour16(
            picture.palette[index][0], picture.palette[index][1], picture.palette[index][2]
        );
    for (int32_t row = 0; row < height; ++row) {
        const int32_t top = chop(static_cast<double>(row) * static_cast<double>(step_y));
        for (int32_t column = 0; column < width; ++column) {
            const int32_t left = chop(static_cast<double>(column) * static_cast<double>(step_x));
            uint32_t red = 0, green = 0, blue = 0;
            for (uint32_t j = 0; j < block_h; ++j) {
                const int32_t y = std::min(top + static_cast<int32_t>(j), picture.height - 1);
                for (uint32_t i = 0; i < block_w; ++i) {
                    const int32_t x = std::min(left + static_cast<int32_t>(i), picture.width - 1);
                    const uint16_t colour =
                        colours[picture.pixels
                                    [static_cast<std::size_t>(y) *
                                         static_cast<std::size_t>(picture.width) +
                                     static_cast<std::size_t>(x)]];
                    red += (colour >> 10) & 31u;
                    green += (colour >> 5) & 31u;
                    blue += colour & 31u;
                }
            }
            out[static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                static_cast<std::size_t>(column)] =
                static_cast<uint16_t>(
                    0x8000u | ((red / count) << 10) | ((green / count) << 5) | (blue / count)
                );
        }
    }
    return out;
}

void MovieMap::paint(
    const DarienMap& map,
    const kingdoms_crusades::AllegiancePictures& pictures,
    int32_t width,
    int32_t height
) {
    // The side pictures are shrunk once for one set of pictures and size.
    if (source_ != &pictures || width_ != width || height_ != height) {
        sides_[0] = shrink_movie_picture(pictures.contested, width, height);
        sides_[1] = shrink_movie_picture(pictures.honor, width, height);
        sides_[2] = shrink_movie_picture(pictures.terror, width, height);
        source_ = &pictures;
    }
    width_ = width;
    height_ = height;
    grid_width_ = pictures.borders.width;
    grid_height_ = pictures.borders.height;
    grid_ = pictures.borders.pixels;
    if (grid_.size() < static_cast<std::size_t>(std::max(grid_width_, 0)) *
                           static_cast<std::size_t>(std::max(grid_height_, 0)))
        grid_.clear();
    samples_ = sides_[1];
    anchors_.clear();
    for (const Territory& territory : map.territories)
        anchors_.push_back({territory.fire_x, territory.fire_y});
    for (std::size_t index = 0; index < map.territories.size(); ++index)
        if (map.territories[index].owner != Owner::honor)
            fill(index, map.territories[index].owner);
}

void MovieMap::fill(std::size_t index, Owner owner) {
    if (index >= anchors_.size() || grid_.empty() || samples_.empty())
        return;
    const std::size_t side_index = static_cast<std::size_t>(owner);
    if (side_index >= sides_.size() || sides_[side_index].size() != samples_.size())
        return;
    const std::vector<uint16_t>& side = sides_[side_index];
    const int32_t gw = grid_width_, gh = grid_height_;
    const int32_t start_x = anchors_[index][0], start_y = anchors_[index][1];
    if (static_cast<uint32_t>(start_x) >= static_cast<uint32_t>(gw) ||
        static_cast<uint32_t>(start_y) >= static_cast<uint32_t>(gh))
        return;
    const double scale_x = static_cast<double>(static_cast<float>(width_)) / gw;
    const double scale_y = static_cast<double>(static_cast<float>(height_)) / gh;
    // Every cell of the borders lies inside the map at its scale.
    const auto paint_at = [&](int32_t x, int32_t y) {
        const int32_t sx = chop(scale_x * x);
        const int32_t sy = chop(scale_y * y);
        const std::size_t at = static_cast<std::size_t>(sy) * static_cast<std::size_t>(width_) +
                               static_cast<std::size_t>(sx);
        samples_[at] = side[at];
    };
    const auto cell = [&](int32_t x, int32_t y) -> uint8_t& {
        return grid_
            [static_cast<std::size_t>(y) * static_cast<std::size_t>(gw) +
             static_cast<std::size_t>(x)];
    };
    // Each visit paints its own point when it is no interior cell, or fills
    // the interior run through it and visits the points above and below
    // the run, from one past its right end to one before its left.
    std::vector<std::array<int32_t, 2>> visits{{start_x, start_y}};
    while (!visits.empty()) {
        const auto [x, y] = visits.back();
        visits.pop_back();
        if (cell(x, y) != 1) {
            paint_at(x, y);
            continue;
        }
        int32_t left = x;
        while (left != 0 && cell(left - 1, y) == 1)
            --left;
        int32_t end = left;
        while (end < gw && cell(end, y) == 1) {
            cell(end, y) = '\n';
            paint_at(end, y);
            ++end;
        }
        if (end != 0 && end < gw)
            paint_at(end, y);
        for (int32_t column = end - 1; column >= std::max(left - 1, 0); --column) {
            if (y != 0)
                visits.push_back({column, y - 1});
            if (y + 1 < gh)
                visits.push_back({column, y + 1});
        }
    }
    restore_movie_marks(grid_, gw, gh, start_x, start_y);
}

int32_t MovieMap::width() const noexcept {
    return width_;
}

int32_t MovieMap::height() const noexcept {
    return height_;
}

std::span<const uint16_t> MovieMap::samples() const noexcept {
    return samples_;
}

// ----------------------------------------------------------------------------
// Playback.

void MoviePlayback::load(MovieScript script) {
    script_ = std::move(script);
    position_ = 0;
    state_ = MovieState::stopped;
}

void MoviePlayback::extend(MovieScript script) {
    script_ = std::move(script);
}

void MoviePlayback::play() noexcept {
    state_ = MovieState::playing;
}

void MoviePlayback::pause() noexcept {
    if (state_ == MovieState::playing)
        state_ = MovieState::paused;
}

void MoviePlayback::stop() noexcept {
    position_ = 0;
    state_ = MovieState::stopped;
}

void MoviePlayback::seek(int32_t frame) noexcept {
    position_ = std::clamp(frame, 0, std::max(0, script_.frame_count));
}

void MoviePlayback::tick() noexcept {
    if (state_ == MovieState::playing)
        position_ += std::max(0.5, script_.frame_count * 0.001);
}

double MoviePlayback::position() const noexcept {
    return position_;
}

MovieState MoviePlayback::state() const noexcept {
    return state_;
}

int32_t MoviePlayback::frame() const noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(script_.first_frame) + static_cast<uint32_t>(position_)
    );
}

int32_t MoviePlayback::frame_count() const noexcept {
    return script_.frame_count;
}

const MovieScript& MoviePlayback::script() const noexcept {
    return script_;
}

// ----------------------------------------------------------------------------
// The frame's items.

void advance_movie_lines(std::span<MovieLine> lines, float step) {
    for (MovieLine& line : lines) {
        const int32_t before = chop(line.life);
        const double life = static_cast<double>(line.life) - static_cast<double>(step);
        line.life = life > 0.0 ? static_cast<float>(life) : 0.0f;
        const double delay = static_cast<double>(line.delay) - static_cast<double>(step);
        line.delay = delay > 0.0 ? static_cast<float>(delay) : 0.0f;
        if (chop(line.life) == before || delay > 0.0)
            continue;
        line.x = moved(line.x, line.dx);
        line.y = moved(line.y, line.dy);
    }
}

std::vector<MovieLabelDraw> draw_movie_lines(
    std::span<MovieLine> lines,
    float step,
    std::array<MovieLabel, 3>& labels,
    const MovieLabel* panel
) {
    advance_movie_lines(lines, step);
    std::vector<MovieLabelDraw> drawn;
    for (const MovieLine& line : lines) {
        if (line.life == 0.0f || line.control < 1 || line.control > 3)
            continue;
        MovieLabel& label = labels[static_cast<std::size_t>(line.control - 1)];
        const double reach = static_cast<double>(kScreenWidth) - static_cast<double>(line.x);
        if (line.control != 1) {
            label.width = chop(reach);
        } else {
            const float right = static_cast<float>(static_cast<double>(label.width) + line.x);
            if (static_cast<float>(kScreenWidth) < right)
                label.width = chop(reach);
        }
        const int32_t x = chop(line.x), y = chop(line.y);
        if (panel == nullptr) {
            // Without a panel the label keeps five pixels on the screen.
            label.x = x < kLabelMargin - label.width    ? kLabelMargin - label.width
                      : x > kScreenWidth - kLabelMargin ? kScreenWidth - kLabelMargin
                                                        : x;
            label.y = y < kLabelMargin - label.height    ? kLabelMargin - label.height
                      : y > kScreenHeight - kLabelMargin ? kScreenHeight - kLabelMargin
                                                         : y;
        } else {
            if (x < panel->x)
                label.x = panel->x;
            else if (x + label.width > panel->x + panel->width)
                label.x = panel->x + panel->width - label.width;
            else
                label.x = x;
            if (y < panel->y)
                label.y = panel->y;
            else if (y + label.height > panel->y + panel->height)
                label.y = panel->y + panel->height - label.height;
            else
                label.y = y;
        }
        drawn.push_back(MovieLabelDraw{line.control, label});
    }
    return drawn;
}

void advance_movie_shields(std::span<MovieShield> shields, float step) {
    for (MovieShield& shield : shields) {
        const int32_t before = chop(shield.life);
        const double life =
            std::max(static_cast<double>(shield.life) - static_cast<double>(step), 0.0);
        shield.life = static_cast<float>(life);
        if (chop(life) == before)
            continue;
        const double opacity =
            static_cast<double>(shield.change) + static_cast<double>(shield.opacity);
        shield.opacity = static_cast<float>(
            shield.change > 0.0f ? std::min(opacity, 255.0) : std::max(opacity, 0.0)
        );
        shield.x = moved(shield.x, shield.dx);
        shield.y = moved(shield.y, shield.dy);
    }
}

std::vector<MovieDraw> draw_movie_shields(std::span<MovieShield> shields, float step) {
    advance_movie_shields(shields, step);
    std::vector<MovieDraw> out;
    out.push_back(request(MovieDraw::Kind::mode, 8));
    out.push_back(request(MovieDraw::Kind::state, 45, 3));
    for (std::size_t record = 0; record < shields.size(); ++record) {
        const MovieShield& shield = shields[record];
        if (shield.life == 0.0f)
            continue;
        if (shield.picture < 0) {
            black_box(
                out,
                chop(shield.opacity),
                chop(shield.x),
                chop(shield.y),
                shield.width,
                shield.height
            );
            continue;
        }
        if (std::bit_cast<uint32_t>(shield.opacity) == std::bit_cast<uint32_t>(255.0f)) {
            out.push_back(request(MovieDraw::Kind::mode, 4));
            continue;
        }
        if (shield.opacity == 0.0f)
            continue;
        out.push_back(request(MovieDraw::Kind::mode, 6));
        const uint32_t colour = (static_cast<uint32_t>(chop(shield.opacity)) << 24) | 0x0fffffffu;
        const auto at = [](int32_t cut, float place) {
            return static_cast<float>(static_cast<double>(cut) + static_cast<double>(place));
        };
        const float x = shield.x, y = shield.y;
        const float x0 = at(kShieldCuts[0], x), x1 = at(kShieldCuts[1], x);
        const float y0 = at(kShieldCuts[2], y), y1 = at(kShieldCuts[3], y);
        const int32_t first = movie_picture_shield + 4 * static_cast<int32_t>(record);
        const std::array<uint32_t, 4> colours{colour, colour, colour, colour};
        out.push_back(quad(MovieDraw::Kind::picture, first, {x, y, x0, y0}, colours));
        out.push_back(quad(MovieDraw::Kind::picture, first + 1, {x0, y, x1, y0}, colours));
        out.push_back(quad(MovieDraw::Kind::picture, first + 2, {x, y0, x0, y1}, colours));
        out.push_back(quad(MovieDraw::Kind::picture, first + 3, {x0, y0, x1, y1}, colours));
    }
    out.push_back(request(MovieDraw::Kind::state, 45, 1));
    return out;
}

MovieVeil make_movie_veil(int32_t x, int32_t y, int32_t columns, int32_t rows) {
    MovieVeil veil{};
    veil.x = x;
    veil.y = y;
    veil.columns = std::max(columns, 0);
    veil.rows = std::max(rows, 0);
    veil.grid.assign(
        static_cast<std::size_t>(veil.columns + 1) * static_cast<std::size_t>(veil.rows + 1), 0xff
    );
    return veil;
}

std::vector<MovieDraw> draw_movie_veil(MovieVeil& veil, int32_t (*random)(int32_t limit)) {
    // A veil of no rows or columns still moves its level and sets the
    // display's modes; it draws no cell.
    const int32_t columns = veil.columns, rows = veil.rows;
    if (veil.grid.size() <
        static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows + 1) + 1)
        return {};
    const auto at = [&](int32_t column, int32_t row) -> uint8_t& {
        return veil.grid
            [static_cast<std::size_t>(columns) * static_cast<std::size_t>(row) +
             static_cast<std::size_t>(column)];
    };
    if (veil.mode != 0) {
        uint8_t level = 0;
        if (veil.mode == 3) {
            const double kept = std::min(static_cast<double>(veil.level) + 4.0, 255.0);
            veil.level = static_cast<float>(kept);
            level = static_cast<uint8_t>(chop(kept));
        } else if (veil.mode == 2) {
            const double kept = std::max(static_cast<double>(veil.level) - 2.5, 0.0);
            veil.level = static_cast<float>(kept);
            level = static_cast<uint8_t>(chop(kept));
        }
        for (int32_t row = 0; row < rows; ++row)
            for (int32_t column = 0; column < columns; ++column) {
                const bool inside = column != 0 && row != 0;
                uint8_t& cell = at(column, row);
                if (veil.mode == 3)
                    cell = inside ? level : std::max(cell, level);
                else if (veil.mode == 2 && inside)
                    cell = level;
                else if (veil.mode == 1 && inside && random != nullptr) {
                    const int32_t next = random(veil.amplitude) + cell - (veil.amplitude >> 1);
                    cell = static_cast<uint8_t>(std::min(next, 255));
                }
            }
    }
    std::vector<MovieDraw> out;
    out.push_back(request(MovieDraw::Kind::mode, 6));
    out.push_back(request(MovieDraw::Kind::mode, 7));
    for (int32_t row = 0; row < rows; ++row) {
        for (int32_t column = 0; column < columns; ++column) {
            const uint32_t tl = static_cast<uint32_t>(at(column, row)) << 24;
            const uint32_t tr = static_cast<uint32_t>(at(column + 1, row)) << 24;
            const uint32_t br = static_cast<uint32_t>(at(column + 1, row + 1)) << 24;
            const uint32_t bl = static_cast<uint32_t>(at(column, row + 1)) << 24;
            if ((tl | tr | br | bl) == 0)
                continue;
            const float x = static_cast<float>(veil.x + kVeilCell * column);
            const float y = static_cast<float>(veil.y + kVeilCell * row);
            out.push_back(quad(
                MovieDraw::Kind::plain,
                movie_picture_black,
                {x, y, x + kVeilCell, y + kVeilCell},
                {tl, tr, br, bl}
            ));
        }
    }
    return out;
}

std::vector<MovieDraw>
draw_movie_flash(MovieFlash& flash, int32_t screen_width, int32_t screen_height) {
    const double strength =
        std::max(static_cast<double>(flash.strength) - static_cast<double>(0.05f), 0.0);
    flash.strength = static_cast<float>(strength);
    flash.colour = static_cast<uint32_t>(chop(strength * 64.0)) << 24;
    if (flash.colour == 0)
        return {};
    const double a = flash.width;
    const int32_t inner_h = chop(static_cast<double>(screen_height) - (a + a));
    const int32_t inner_w = chop(static_cast<double>(screen_width) - (a + a));
    const float w = flash.width;
    const float bottom = static_cast<float>(a + inner_h);
    const float right = static_cast<float>(a + inner_w);
    const float far_bottom = static_cast<float>(a + inner_h + a);
    const float far_right = static_cast<float>(a + inner_w + a);
    // The bottom edge's lower row adds the width to its upper row as kept.
    const float bottom_edge = static_cast<float>(static_cast<double>(bottom) + a);
    const uint32_t c = flash.colour;
    std::vector<MovieDraw> out;
    out.push_back(request(MovieDraw::Kind::mode, 6));
    const auto edge = [&](std::array<float, 4> box, std::array<uint32_t, 4> colours) {
        out.push_back(quad(MovieDraw::Kind::picture, movie_picture_red, box, colours, false));
    };
    edge({0, 0, w, w}, {c, c, 0, c});
    edge({0, w, w, bottom}, {c, 0, 0, c});
    edge({0, bottom, w, far_bottom}, {c, 0, c, c});
    edge({w, bottom, right, bottom_edge}, {0, 0, c, c});
    edge({right, bottom, far_right, far_bottom}, {0, c, c, c});
    edge({right, w, far_right, bottom}, {0, c, c, 0});
    edge({right, 0, far_right, w}, {c, c, c, 0});
    edge({w, 0, right, w}, {c, c, 0, 0});
    return out;
}

float movie_step(double frames_per_second) noexcept {
    // Ten and a half frames a second or fewer take a whole step.
    return std::clamp(static_cast<float>(10.5 / std::max(frames_per_second, 10.5)), 0.1f, 1.0f);
}

// ----------------------------------------------------------------------------
// The screens.

struct MovieDialogues::State {
    enum class Mode : int32_t { none, turn_movie, replay, end_of_war };

    const BoneyardsService* service{};
    Mode mode{Mode::none};
    CrusadesData data{};
    bool from_end_of_war{};
    bool panel_dirty{};
    bool frame_dirty{};
    std::vector<shown::DialogueNotice> notices{};
    bool war_room_wanted{};
    uint64_t last_clock{};
    bool clock_started{};

    // The replay.
    MoviePlayback playback{};
    MovieScript script{};
    std::string status{};
    std::string pending_url{};
    uint64_t download_started{};
    int32_t next_file{};
    bool first_file_in{};
    MovieMap viewer_map{};
    std::vector<Owner> viewer_owners{}; ///< who holds each territory on the viewer's map
    std::vector<MapPiece> pieces{};
    bool map_wanted{};

    // The turn movie and the end of war.
    std::span<const MovieItem> items{};
    float elapsed{};
    int32_t fade{};
    float fade_opacity{};
    bool map_shown{};
    std::vector<MovieLine> lines{};
    std::array<std::string, 3> captions{};
    std::array<MovieLabel, 3> labels{};
    std::array<bool, 3> label_shown{};
    MovieLabel panel_box{0, 0, kScreenWidth, kScreenHeight};
    std::vector<MovieShield> shields{};
    MovieVeil veil{};
    MovieFlash flash{};
    MovieMap turn_map{};
    DarienMap turn_owners{};
    bool closing{};
    std::vector<uint16_t> shield_samples[2]{};
    int32_t shield_width[2]{};
    int32_t shield_height[2]{};

    // What the screens draw.
    Layer under{};
    Layer over{};
    std::array<std::vector<uint16_t>, 4> piece_samples{};
    std::vector<shown::DialoguePicture> pictures{};

    void close() {
        // A file arriving after this is not the replay's: the mode says so.
        mode = Mode::none;
        notices.clear();
        pictures.clear();
    }

    // ---- the replay

    void start_download(int32_t index) {
        next_file = index;
        const std::string url = replay_address(data.map.darien_id, index);
        if (service != nullptr && service->fetch_file != nullptr) {
            char dest[512] = {};
            const ServiceResult result =
                service->fetch_file(service->user, url.c_str(), dest, sizeof dest);
            if (result == ServiceResult::ok || result == ServiceResult::pending) {
                pending_url = url;
                download_started = last_clock;
                status = replay_download_line(index);
                panel_dirty = true;
                return;
            }
        }
        download_failed();
    }

    void download_failed() {
        pending_url.clear();
        const std::string line =
            first_file_in ? shown_text(kMovieDownloadFailed) : no_replay_line();
        status = first_file_in ? line : "";
        notices.push_back({line, false, !first_file_in});
        panel_dirty = true;
    }

    /// Leaves the viewer on its caption, ignoring any late reply.
    void no_replay() {
        pending_url.clear();
        status = no_replay_line();
        panel_dirty = true;
    }

    /// Sets the viewer's controls when a download or a button changes playback.
    void replay_controls(Widget& panel) const {
        const auto face = [](bool enabled) {
            return enabled ? ops::face::unpressed : ops::face::disabled;
        };
        const auto state = playback.state();
        parts::set_face(panel, "Ok", ops::face::unpressed);
        parts::set_face(panel, "Play", face(first_file_in && state != MovieState::playing));
        parts::set_face(panel, "Pause", face(state == MovieState::playing));
        parts::set_face(panel, "Stop", face(state != MovieState::stopped));
        // The viewer keeps its track in sight even before there is any travel.
        if (playback.frame_count() > 0)
            return;
        if (auto* track = parts::find(panel, "MovieSlider")) {
            const auto index = static_cast<std::size_t>(track - panel.children.data());
            if (auto slider_parts = parts::slider_at(panel, index); !slider_parts.empty()) {
                parts::ScrollBar bar(slider_parts);
                // Place the thumb while the panel still has its initial range.
                if (bar.slider.maximum > 0)
                    ops::slider_set_index(&bar.slider, 0, bar.access());
                track->maximum = 0;
                ops::slider_state(&bar.slider.window, face(first_file_in), bar.access());
                bar.display();
            }
        }
    }

    /// Paints the whole map as it is before the film's first change.
    void paint_opening() {
        DarienMap map = data.map;
        auto owner = script.initial.begin();
        for (Territory& territory : map.territories)
            territory.owner = *owner++;
        viewer_owners = script.initial;
        viewer_map.paint(map, data.pictures, kViewerMapWidth, kViewerMapHeight);
        replay_pictures();
    }

    /// Brings the map to the replay's place by filling the territories that change hands.
    ///
    /// @quirk Two neighbours share the samples of their border, which show the one filled last.
    /// The territories that keep their owner are not filled again, so these samples depend on
    /// what the map showed before.
    void refill_to_place() {
        std::vector<Owner> wanted = script.initial;
        const auto now = static_cast<uint32_t>(playback.frame());
        for (const MovieEvent& event : playback.script().events)
            if (static_cast<uint32_t>(event.frame) < now)
                wanted[territory_of(event)] = event.owner;
        for (std::size_t index = 0; index < wanted.size(); ++index)
            if (viewer_owners[index] != wanted[index])
                fill_territory(index, wanted[index]);
        replay_pictures();
    }

    /// Returns the place in the map of the territory a change is for: the film's reader keeps
    /// no change of any other.
    std::size_t territory_of(const MovieEvent& event) const {
        return static_cast<std::size_t>(kingdoms_crusades::find_territory(data.map, event.terr_id));
    }

    void fill_territory(std::size_t index, Owner owner) {
        viewer_owners[index] = owner;
        viewer_map.fill(index, owner);
    }

    /// Fills the changes the replay passes in this frame. A change that a late file brings
    /// for a frame gone by waits until the player moves the slider or stops the film.
    void advance_replay() {
        const double before = playback.position();
        playback.tick();
        const double after = playback.position();
        if (after == before)
            return;
        const auto start = static_cast<uint32_t>(playback.script().first_frame);
        for (const MovieEvent& event : playback.script().events) {
            const double place = static_cast<uint32_t>(event.frame);
            if (place >= start + before && place < start + after)
                fill_territory(territory_of(event), event.owner);
        }
        replay_pictures();
    }

    void take_file(const std::vector<uint8_t>& bytes) {
        const bool first = !first_file_in;
        const auto previous = script.events.size();
        const MovieFileRead read = read_movie_file(bytes, data.map, first, &script);
        // An empty destination is also how a refused connection or a
        // missing file can arrive. A starting map alone is no film either.
        if (first && (script.events.empty() || script.frame_count <= 0)) {
            no_replay();
            replay_pictures();
            return;
        }
        if (first) {
            playback.load(script);
            first_file_in = true;
            playback.play();
        } else {
            playback.extend(script);
        }
        status.clear();
        panel_dirty = true;
        if (read.more && script.events.size() > previous)
            start_download(next_file + 1);
        if (first)
            paint_opening();
        else if (pending_url.empty())
            replay_pictures();
    }

    /// Shades the download or unavailable caption and its background together.
    void replay_pictures() {
        pictures.clear();
        const std::span<const uint16_t> map = viewer_map.samples();
        if (!map.empty())
            cut_pieces(map, viewer_map.width(), viewer_map.height(), false);
        if (pending_url.empty() && (first_file_in || status.empty()))
            return;
        // The right edge is one column beyond the map. It ends above the bottom edge.
        constexpr int32_t width = kViewerMapWidth + 1;
        static const Layer band = [] {
            constexpr uint16_t edge = 0xb148, black = 0x8000;
            constexpr uint8_t opaque = 255, shade = 128;
            Layer line;
            line.samples.reserve(width * kDownloadHeight);
            line.alpha.reserve(width * kDownloadHeight);
            for (int y = 0; y < kDownloadHeight; ++y) {
                for (int x = 0; x < width; ++x) {
                    const bool rim = x == 0 || x == width - 1 || y == 0 || y == kDownloadHeight - 1;
                    line.samples.push_back(rim ? edge : black);
                    line.alpha.push_back(rim ? opaque : shade);
                }
            }
            line.samples.back() = kClear;
            return line;
        }();
        pictures.push_back(
            {"Message", width, kDownloadHeight, band.samples, -1, 0, band.alpha, false}
        );
    }

    /// Cuts a small map into the panel's four pieces, each its own picture.
    /// Hands each piece's samples of a map to a taker: the map is cut at the
    /// first piece's size, and a piece's samples past the map are left out.
    template <typename Take>
    void walk_pieces(std::span<const uint16_t> map, int32_t width, int32_t height, Take&& take) {
        if (pieces.size() != 4)
            return;
        const int32_t split_x = pieces[0].width, split_y = pieces[0].height;
        for (std::size_t index = 0; index < 4; ++index) {
            const MapPiece& piece = pieces[index];
            const int32_t left = index % 2 == 0 ? 0 : split_x;
            const int32_t top = index < 2 ? 0 : split_y;
            for (int32_t row = 0; row < piece.height; ++row)
                for (int32_t column = 0; column < piece.width; ++column) {
                    const int32_t x = left + column, y = top + row;
                    if (x >= width || y >= height)
                        continue;
                    take(
                        index,
                        row,
                        column,
                        map[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                            static_cast<std::size_t>(x)]
                    );
                }
        }
    }

    void cut_pieces(std::span<const uint16_t> map, int32_t width, int32_t height, bool beneath) {
        frame_dirty = true;
        if (pieces.size() != 4)
            return;
        for (std::size_t index = 0; index < 4; ++index)
            piece_samples[index].assign(
                static_cast<std::size_t>(std::max(pieces[index].width, 0)) *
                    static_cast<std::size_t>(std::max(pieces[index].height, 0)),
                kClear
            );
        walk_pieces(
            map,
            width,
            height,
            [&](std::size_t index, int32_t row, int32_t column, uint16_t sample) {
                piece_samples[index]
                             [static_cast<std::size_t>(row) *
                                  static_cast<std::size_t>(pieces[index].width) +
                              static_cast<std::size_t>(column)] = sample;
            }
        );
        for (std::size_t index = 0; index < 4; ++index) {
            const MapPiece& piece = pieces[index];
            if (piece.width <= 0 || piece.height <= 0)
                continue;
            shown::DialoguePicture picture{};
            picture.control = piece.control;
            picture.width = piece.width;
            picture.height = piece.height;
            picture.samples = piece_samples[index];
            picture.under = beneath;
            pictures.push_back(picture);
        }
    }

    // ---- the turn movie and the end of war

    void start_stage(std::span<const MovieItem> script_items) {
        items = script_items;
        elapsed = 0;
        fade = 0;
        fade_opacity = 0;
        map_shown = false;
        lines.clear();
        captions = {};
        label_shown = {};
        shields.clear();
        flash = MovieFlash{};
        closing = false;
        under.clear();
        over.clear();
        for (int side = 0; side < 2; ++side) {
            const IndexedPicture& picture = side == 0 ? data.honor_shield : data.terror_shield;
            shield_width[side] = picture.width;
            shield_height[side] = picture.height;
            shield_samples[side].assign(picture.pixels.size(), kClear);
            std::size_t at = 0;
            for (const uint8_t index : picture.pixels) {
                if (index != kShieldClearIndex)
                    shield_samples[side][at] = kingdoms_crusades::picture_colour16(
                        picture.palette[index][0],
                        picture.palette[index][1],
                        picture.palette[index][2]
                    );
                ++at;
            }
        }
    }

    void add_line(const MovieItem& item) {
        MovieLine line{};
        line.control = chop(item.values[0]);
        line.x = unsigned_float(chop(item.values[1]));
        line.y = unsigned_float(chop(item.values[2]));
        line.life = unsigned_float(chop(item.values[3]));
        line.dx = item.values[4];
        line.dy = item.values[5];
        line.delay = unsigned_float(chop(item.values[6]));
        lines.push_back(line);
        // The scripts' lines name the three labels only.
        captions.at(static_cast<std::size_t>(line.control - 1)) =
            item.text == nullptr ? std::string{} : worded(item.text);
    }

    /// A shield's place, motion, opacity and life from its item.
    static void set_course(MovieShield& shield, const MovieItem& item, float x, float y) {
        shield.x = x;
        shield.y = y;
        shield.dx = item.values[2];
        shield.dy = item.values[3];
        shield.opacity = unsigned_float(chop(item.values[4]));
        shield.change = item.values[5];
        shield.life = unsigned_float(chop(item.values[6]));
    }

    void add_shield(const MovieItem& item) {
        MovieShield shield{};
        shield.picture = item.value;
        set_course(
            shield,
            item,
            static_cast<float>(chop(item.values[0])),
            static_cast<float>(chop(item.values[1]))
        );
        shield.width = chop(item.values[7]);
        shield.height = chop(item.values[8]);
        shields.push_back(shield);
    }

    void change_shield(const MovieItem& item) {
        for (MovieShield& shield : shields) {
            if (shield.picture < 0 || shield.picture != item.value)
                continue;
            // A change reads its place without a sign; a new shield with one.
            set_course(
                shield,
                item,
                unsigned_float(chop(item.values[0])),
                unsigned_float(chop(item.values[1]))
            );
        }
    }

    void take_group(const MovieItem& item) {
        for (const int32_t terr_id : item.ids) {
            if (terr_id == 0)
                continue;
            const int index = kingdoms_crusades::find_territory(turn_owners, terr_id);
            if (index < 0)
                continue;
            const Owner owner = static_cast<Owner>(item.value);
            turn_owners.territories[static_cast<std::size_t>(index)].owner = owner;
            turn_map.fill(static_cast<std::size_t>(index), owner);
        }
    }

    /// Acts on the items whose time falls in this frame, in their order.
    void dispatch(float step) {
        const bool turn = mode == Mode::turn_movie;
        for (const MovieItem& item : items) {
            const double until = static_cast<double>(item.at) - static_cast<double>(elapsed);
            if (until < 0.0 || !(until < static_cast<double>(step)))
                continue;
            switch (item.kind) {
            case item_line:
                add_line(item);
                break;
            case item_flash:
                if (turn)
                    flash.strength = 1.0f;
                break;
            case item_flash_width:
                if (turn)
                    flash.width = static_cast<float>(item.value);
                break;
            case item_map:
                if (turn)
                    map_shown = item.value != 0;
                break;
            case item_territories:
                if (turn)
                    take_group(item);
                break;
            case item_fade:
                fade = item.value;
                break;
            case item_veil:
                if (turn)
                    veil.mode = item.value;
                break;
            case item_shield:
                add_shield(item);
                break;
            case item_shield_change:
                change_shield(item);
                break;
            case item_close:
                closing = true;
                break;
            default:
                break;
            }
        }
    }

    /// One frame of the turn movie or the end of war: its items act, then
    /// the frame is drawn and the clock moves on.
    void stage_frame(float step) {
        dispatch(step);
        // The fade's black quad covers the screen each frame: opaque in its
        // second mode, and a little more of what was there in its first.
        if (fade == 1 || fade == 2)
            fade_opacity =
                fade == 2 ? 255.0f : fade_opacity + (255.0f - fade_opacity) * 4.0f / 255.0f;
        under.clear();
        if (fade == 1 || fade == 2) {
            const int32_t opacity = std::clamp(chop(fade_opacity + 0.5f), 0, 255);
            for (int32_t y = 0; y < kScreenHeight; ++y)
                for (int32_t x = 0; x < kScreenWidth; ++x)
                    under.blend(x, y, 0, opacity);
        }
        Pictures sources{};
        for (int side = 0; side < 2; ++side) {
            sources.shields[side] = &shield_samples[side];
            sources.shield_width[side] = shield_width[side];
            sources.shield_height[side] = shield_height[side];
        }
        for (const MovieShield& shield : shields)
            sources.shield_of_record.push_back(shield.picture);
        // Only the turn movie shows its map.
        if (map_shown) {
            draw_turn_map();
            const std::vector<MovieDraw> dark = draw_movie_veil(veil, nullptr);
            draw_requests(under, dark, sources);
        }
        const std::vector<MovieLabelDraw> placed =
            draw_movie_lines(lines, step, labels, &panel_box);
        label_shown = {};
        for (const MovieLabelDraw& draw : placed)
            label_shown[static_cast<std::size_t>(draw.control - 1)] = true;
        over.clear();
        const std::vector<MovieDraw> shown_shields = draw_movie_shields(shields, step);
        draw_requests(over, shown_shields, sources);
        if (mode == Mode::turn_movie) {
            const std::vector<MovieDraw> edges =
                draw_movie_flash(flash, kScreenWidth, kScreenHeight);
            draw_requests(over, edges, sources);
        }
        elapsed = static_cast<float>(static_cast<double>(step) + static_cast<double>(elapsed));
        stage_pictures();
        panel_dirty = true;
    }

    /// Lays the turn movie's map into the layer under the labels, each of
    /// its four pieces at its control.
    void draw_turn_map() {
        walk_pieces(
            turn_map.samples(),
            turn_map.width(),
            turn_map.height(),
            [&](std::size_t index, int32_t row, int32_t column, uint16_t sample) {
                if (sample != kClear)
                    under.blend(pieces[index].x + column, pieces[index].y + row, sample, 255);
            }
        );
    }

    void stage_pictures() {
        pictures.clear();
        for (Layer* layer : {&under, &over}) {
            shown::DialoguePicture picture{};
            picture.x = -panel_box.x;
            picture.y = -panel_box.y;
            picture.width = kScreenWidth;
            picture.height = kScreenHeight;
            picture.samples = layer->samples;
            picture.alpha = layer->alpha;
            picture.under = layer == &under;
            pictures.push_back(picture);
        }
        frame_dirty = true;
    }

    /// Puts the labels' places, widths and captions in the panel. The first label's lines stand
    /// in its middle, the others' start at its left.
    void place_labels(Widget& panel) {
        constexpr int32_t centred = 0, left = 1;
        std::size_t index = 0;
        for (const MovieLabel& label : labels) {
            const std::string name = "Text" + std::to_string(++index);
            Widget* control = parts::find(panel, name);
            if (control == nullptr)
                continue;
            control->x = label.x;
            control->y = label.y;
            control->width = label.width;
            set_caption(
                panel,
                name,
                label_shown[index - 1] ? captions[index - 1] : std::string{},
                index == 1 ? centred : left
            );
        }
    }
};

MovieDialogues::MovieDialogues() : state_(std::make_unique<State>()) {
}

MovieDialogues::~MovieDialogues() = default;

void MovieDialogues::bind(const BoneyardsService* service) {
    state_->service = service;
    state_->war_room_wanted = state_->map_wanted = false;
    state_->close();
}

bool MovieDialogues::open_turn_movie(const CrusadesData& data) {
    if (data.map.territories.empty())
        return false;
    State& state = *state_;
    state.data = data;
    state.mode = State::Mode::turn_movie;
    state.turn_owners = data.map;
    for (Territory& territory : state.turn_owners.territories) {
        territory.owner = Owner::honor;
        if (std::ranges::find(kTurnContested, territory.terr_id) != std::end(kTurnContested))
            territory.owner = Owner::contested;
        if (std::ranges::find(kTurnTerror, territory.terr_id) != std::end(kTurnTerror))
            territory.owner = Owner::terror;
    }
    state.turn_map = MovieMap{};
    state.turn_map.paint(state.turn_owners, state.data.pictures, kTurnMapWidth, kTurnMapHeight);
    state.start_stage(kTurnMovie);
    state.pictures.clear();
    return true;
}

bool MovieDialogues::open_end_of_war(const CrusadesData& data) {
    if (!data.map.war_over)
        return false;
    State& state = *state_;
    state.data = data;
    state.mode = State::Mode::end_of_war;
    state.start_stage(
        data.map.honor_won ? std::span<const MovieItem>(kHonorWon)
                           : std::span<const MovieItem>(kTerrorWon)
    );
    state.pictures.clear();
    return true;
}

bool MovieDialogues::open_replay(const CrusadesData& data) {
    if (data.map.territories.empty())
        return false;
    State& state = *state_;
    const bool from_end = state.mode == State::Mode::end_of_war;
    state.data = data;
    // The film starts from the owners the game is installed with, not from today's.
    auto letter = data.opening_owners.begin();
    for (Territory& territory : state.data.map.territories)
        territory.owner = letter == data.opening_owners.end()
                              ? Owner::contested
                              : letter_owner(*letter++, Owner::contested);
    state.mode = State::Mode::replay;
    state.from_end_of_war = from_end;
    state.script = MovieScript{};
    state.playback.load(MovieScript{});
    state.first_file_in = false;
    state.notices.clear();
    state.status.clear();
    state.pictures.clear();
    state.viewer_map = MovieMap{};
    if (data.map.darien_id.empty())
        state.no_replay();
    else if (!data.map.war_over || from_end)
        state.start_download(0);
    return true;
}

void MovieDialogues::on_file_arrived(const char* url, const char* path, int32_t status) {
    State& state = *state_;
    if (state.mode != State::Mode::replay || state.pending_url.empty() || url == nullptr ||
        state.pending_url != url)
        return;
    state.pending_url.clear();
    std::vector<uint8_t> bytes;
    if (status == kFetchFailed || path == nullptr || !read_file(path, &bytes)) {
        state.download_failed();
        state.replay_pictures();
        return;
    }
    state.take_file(bytes);
}

void MovieDialogues::pump(uint64_t clock_ms) {
    State& state = *state_;
    if (!state.clock_started || clock_ms < state.last_clock) {
        state.clock_started = true;
        state.download_started = clock_ms;
        state.last_clock = clock_ms;
        return;
    }
    const uint64_t passed = clock_ms - state.last_clock;
    if (passed == 0)
        return;
    state.last_clock = clock_ms;
    const float step = movie_step(1000.0 / static_cast<double>(passed));
    switch (state.mode) {
    case State::Mode::replay:
        if (state.data.map.war_over && !state.from_end_of_war) {
            const CrusadesData data = state.data;
            (void)open_end_of_war(data);
            return;
        }
        if (!state.pending_url.empty() && clock_ms - state.download_started >= kDownloadTimeoutMs) {
            if (state.first_file_in)
                state.download_failed();
            else
                state.no_replay();
            state.replay_pictures();
        }
        state.advance_replay();
        return;
    case State::Mode::turn_movie:
    case State::Mode::end_of_war:
        state.stage_frame(step);
        if (state.closing) {
            state.closing = false;
            if (state.mode == State::Mode::turn_movie) {
                dismiss();
            } else {
                const CrusadesData data = state.data;
                (void)open_replay(data);
            }
        }
        return;
    case State::Mode::none:
        return;
    }
}

std::string_view MovieDialogues::screen() const {
    switch (state_->mode) {
    case State::Mode::turn_movie:
    case State::Mode::end_of_war:
        return kMovieScreen;
    case State::Mode::replay:
        return kViewerScreen;
    case State::Mode::none:
        break;
    }
    return {};
}

void MovieDialogues::opened(Widget& panel, const oa::AssetStore&) {
    State& state = *state_;
    state.pieces = map_pieces(panel);
    state.panel_box = MovieLabel{panel.x, panel.y, panel.width, panel.height};
    if (state.mode == State::Mode::replay) {
        if (auto* message = parts::find(panel, "Message")) {
            message->height = kDownloadHeight;
            message->font.name.text = "B_Times New Roman (100).gaf";
        }
        if (Widget* slider = parts::find(panel, "MovieSlider"))
            slider->step = kViewerPageFrames;
        if (!state.from_end_of_war && !state.data.map.war_begun) {
            // Escape presses Cancel, also while it is out of sight.
            parts::hide(panel, "Cancel");
            parts::set_face(panel, "Cancel", ops::face::unpressed);
        }
        state.replay_controls(panel);
        state.replay_pictures();
        set_caption(panel, "Message", state.status);
        return;
    }
    int32_t number = 0;
    for (MovieLabel& place : state.labels)
        if (const Widget* label = parts::find(panel, "Text" + std::to_string(++number)))
            place = MovieLabel{label->x, label->y, label->width, label->height};
    // The movie draws its pieces, lines and shields itself; its Okay
    // button takes presses but is never drawn.
    if (Widget* okay = parts::find(panel, "Okay")) {
        okay->frames.clear();
        for (auto& caption : okay->texts)
            caption.text = {};
    }
    if (state.mode == State::Mode::turn_movie)
        state.veil =
            state.pieces.empty()
                ? MovieVeil{}
                : make_movie_veil(state.pieces[0].x, state.pieces[0].y, kVeilColumns, kVeilRows);
    state.place_labels(panel);
}

bool MovieDialogues::refresh(Widget& panel, const oa::AssetStore&) {
    State& state = *state_;
    if (state.mode == State::Mode::none)
        return false;
    const bool changed = state.panel_dirty || state.frame_dirty;
    if (state.mode == State::Mode::replay && state.panel_dirty)
        state.replay_controls(panel);
    state.panel_dirty = false;
    state.frame_dirty = false;
    if (state.mode == State::Mode::replay)
        set_caption(panel, "Message", state.status);
    else
        state.place_labels(panel);
    return changed;
}

void MovieDialogues::press(Widget& panel, std::string_view control) {
    State& state = *state_;
    if (state.mode != State::Mode::replay) {
        if (control == "Ok" || control == "Okay" || control == "Cancel")
            dismiss();
        return;
    }
    const auto leave = [&state](bool& wanted) {
        wanted = true;
        state.close();
    };
    const auto* button = parts::find(panel, control);
    if (!button || button->state == ops::face::disabled)
        return;
    if (control == "Cancel") {
        leave(state.war_room_wanted);
        return;
    }
    if (control == "Ok") {
        // After a war's end a film stays until the next war has begun.
        if (!state.first_file_in || !state.data.map.war_over || state.data.map.war_begun)
            leave(state.map_wanted);
        return;
    }
    if (!state.first_file_in)
        return;
    if (control == "Play")
        state.playback.play();
    else if (control == "Pause")
        state.playback.pause();
    else if (control == "Stop") {
        state.playback.stop();
        state.refill_to_place();
    } else
        return;
    state.panel_dirty = true;
}

bool MovieDialogues::holds(std::string_view screen) const {
    // One movie screen closes as the other opens; a console stays under both.
    return screen != kMovieScreen && screen != kViewerScreen;
}

void MovieDialogues::dismiss() {
    // The end of a war plays to its end.
    if (state_->mode != State::Mode::end_of_war)
        state_->close();
}

shown::DialogueNotice MovieDialogues::take_notice() {
    auto& notices = state_->notices;
    if (notices.empty())
        return {};
    auto notice = std::move(notices.front());
    notices.erase(notices.begin());
    return notice;
}

void MovieDialogues::agree() {
    if (state_->mode == State::Mode::replay && !state_->first_file_in) {
        state_->war_room_wanted = true;
        state_->close();
    }
}

bool MovieDialogues::war_room_wanted() {
    return std::exchange(state_->war_room_wanted, false);
}

bool MovieDialogues::map_wanted() {
    return std::exchange(state_->map_wanted, false);
}

void MovieDialogues::follow_war(const DarienMap& map) {
    state_->data.map.war_begun = map.war_begun;
}

shown::DialogueIcon MovieDialogues::backdrop() const {
    if (state_->mode != State::Mode::replay)
        return {};
    return {"BYFakeMetaMapBG.GAF", "BYFakeMetaMapBG", 0};
}

bool MovieDialogues::pointer_hidden() const {
    return state_->mode == State::Mode::end_of_war;
}

std::size_t MovieDialogues::text_limit(std::string_view) const {
    return 0;
}

bool MovieDialogues::masked(std::string_view) const {
    return false;
}

std::span<const shown::DialoguePicture> MovieDialogues::pictures() const {
    return state_->pictures;
}

shown::DialogueScroll MovieDialogues::scroll() const {
    const int32_t last = state_->mode == State::Mode::replay ? state_->playback.frame_count() : 0;
    if (last <= 0)
        return {};
    // The film runs on past its end while it plays; the slider waits there.
    const double place = std::min<double>(state_->playback.position(), last);
    return {"MovieSlider", last, static_cast<int32_t>(place)};
}

void MovieDialogues::scroll_to(int32_t position) {
    State& state = *state_;
    if (state.mode != State::Mode::replay || !state.first_file_in)
        return;
    state.playback.seek(position);
    state.refill_to_place();
}

} // namespace oa::boneyards::kingdoms_crusades_movies
