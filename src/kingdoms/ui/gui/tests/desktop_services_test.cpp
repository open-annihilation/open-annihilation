// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, font and sound operations with and without an installed handler.
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstring>
#include <string_view>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/desktop_services_test.txt"
};

enum GuiLoadFontWithColorBuffer : int8_t { gui_load_font_with_color_handler };

struct GuiLoadFontWithColorCase {
    const char* name{};
    uint32_t file{};
    uint32_t color{};
    int32_t result{};
    /// Index into gui_load_font_with_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GuiLoadFontWithColorCalled : uint8_t { gui_load_font_with_color_calls_load };

inline const auto& gui_load_font_with_color_cases =
    reference_file.cases<GuiLoadFontWithColorCase, 3>("gui_load_font_with_color");
inline const auto& gui_load_font_with_color_calls =
    reference_file.calls<GuiLoadFontWithColorCalled, 3, 2>("gui_load_font_with_color");

enum GuiReadSoundIdBuffer : int8_t { gui_read_sound_id_handler };

struct GuiReadSoundIdCase {
    const char* name{};
    uint32_t stream{};
    int32_t result{};
    /// Index into gui_read_sound_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GuiReadSoundIdCalled : uint8_t { gui_read_sound_id_calls_read };

inline const auto& gui_read_sound_id_cases =
    reference_file.cases<GuiReadSoundIdCase, 3>("gui_read_sound_id");
inline const auto& gui_read_sound_id_calls =
    reference_file.calls<GuiReadSoundIdCalled, 2, 2>("gui_read_sound_id");

struct Invocation {
    unsigned count{};
    const void* receiver{};
    uint32_t arguments[2]{};
    uint32_t result{};

    static uint32_t record(void* context, const void* object, uint32_t first, uint32_t second = 0) {
        auto& call = *static_cast<Invocation*>(context);
        ++call.count;
        call.receiver = object;
        call.arguments[0] = first;
        call.arguments[1] = second;
        return call.result;
    }
};

template <typename Handler, typename Cases, typename Calls, typename Invoke>
void check_dispatch(
    const Cases& cases, const Calls& calls, DesktopServiceHooks hooks, Invoke invoke
) {
    for (const auto& sample : cases) {
        Handler handler{};
        const Handler before = handler;
        const bool installed = std::string_view(sample.name) != "absent";
        Invocation actual{};
        hooks.context = &actual;
        if (sample.call_count != 0) {
            const auto& result = calls[sample.first_call].result;
            OA_CHECK(result.buffer == -1);
            actual.result = static_cast<uint32_t>(result.offset);
        }
        invoke(installed ? &handler : nullptr, sample, hooks);
        OA_CHECK(std::memcmp(&handler, &before, sizeof handler) == 0);
        OA_CHECK(actual.count == sample.call_count);
        if (sample.call_count != 0) {
            const auto& expected = calls[sample.first_call];
            OA_CHECK(actual.receiver == &handler);
            OA_CHECK(expected.arguments[0].buffer == 0);
            OA_CHECK(expected.arguments[0].offset == 0);
            for (unsigned i = 1; i < expected.argument_count; ++i) {
                OA_CHECK(expected.arguments[i].buffer == -1);
                OA_CHECK(actual.arguments[i - 1] == expected.arguments[i].offset);
            }
        }
    }
}

void check_font_load() {
    DesktopServiceHooks hooks{};
    hooks.load_font = [](void* context, KingdomsFontHandler& fonts, oa_ref32 file, uint32_t color) {
        return static_cast<int32_t>(Invocation::record(context, &fonts, file, color));
    };
    check_dispatch<KingdomsFontHandler>(
        gui_load_font_with_color_cases,
        gui_load_font_with_color_calls,
        hooks,
        [](auto* fonts, const auto& sample, const auto& operations) {
            OA_CHECK(
                gui_load_font_with_color(fonts, sample.file, sample.color, operations) ==
                sample.result
            );
        }
    );
}

void check_sound_read() {
    DesktopServiceHooks hooks{};
    hooks.read_sound = [](void* context, KingdomsSoundHandler& sounds, oa_ref32 stream) {
        return static_cast<int32_t>(Invocation::record(context, &sounds, stream));
    };
    check_dispatch<KingdomsSoundHandler>(
        gui_read_sound_id_cases,
        gui_read_sound_id_calls,
        hooks,
        [](auto* sounds, const auto& sample, const auto& operations) {
            OA_CHECK(gui_read_sound_id(sounds, sample.stream, operations) == sample.result);
        }
    );
}

void check_required_operations() {
    KingdomsFontHandler fonts{};
    KingdomsSoundHandler sounds{};
    oa::test::expect_not_implemented("load_font", [&] {
        (void)gui_load_font_with_color(&fonts, 0, 0, {});
    });
    oa::test::expect_not_implemented("read_sound", [&] {
        (void)gui_read_sound_id(&sounds, 0, {});
    });
}

} // namespace

int main() {
    check_font_load();
    check_sound_read();
    check_required_operations();
    return oa::test::check_exit_status();
}
