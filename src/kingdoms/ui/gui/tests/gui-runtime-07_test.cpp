// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, font and sound operations with and without an installed handler.
#include "oa/kingdoms/ui/gui/desktop_services.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set nkhntzyzkh, 3 cases. Do not edit by hand.
enum GuiDesktopWindowAtBuffer : int8_t { gui_desktop_window_at_desktop };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiDesktopWindowAtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiDesktopWindowAtCase {
    const char* name{};
    int32_t x{};
    int32_t y{};
    uint32_t result{};
    /// Index into gui_desktop_window_at_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiDesktopWindowAtCase gui_desktop_window_at_cases[] = {
    {"absent", -233, 741, 0u, 0, 0},
    {"present", -233, 741, 3853752436u, 0, 1},
    {"zero arguments", 0, 0, 0u, 1, 1},
};

enum GuiDesktopWindowAtCalled : uint8_t { gui_desktop_window_at_calls_hit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiDesktopWindowAtCall {
    GuiDesktopWindowAtCalled called{};
    uint8_t argument_count{};
    GuiDesktopWindowAtRef arguments[3]{};
    GuiDesktopWindowAtRef result{};
};

inline constexpr GuiDesktopWindowAtCall gui_desktop_window_at_calls[] = {
    {gui_desktop_window_at_calls_hit,
     3,
     {{gui_desktop_window_at_desktop, 0}, {-1, 4294967063}, {-1, 741}},
     {-1, 3853752436}},
    {gui_desktop_window_at_calls_hit,
     3,
     {{gui_desktop_window_at_desktop, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases nkhntzyzkh.

// Reference cases, generated: set yzgssxwptm, 3 cases. Do not edit by hand.
enum GuiLoadFontWithColorBuffer : int8_t { gui_load_font_with_color_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiLoadFontWithColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiLoadFontWithColorCase {
    const char* name{};
    uint32_t file{};
    uint32_t color{};
    int32_t result{};
    /// Index into gui_load_font_with_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiLoadFontWithColorCase gui_load_font_with_color_cases[] = {
    {"absent", 2305114913u, 4279246896u, -1, 0, 0},
    {"present", 2305114913u, 4279246896u, 11, 0, 1},
    {"zero arguments", 0u, 0u, -1, 1, 1},
};

enum GuiLoadFontWithColorCalled : uint8_t { gui_load_font_with_color_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiLoadFontWithColorCall {
    GuiLoadFontWithColorCalled called{};
    uint8_t argument_count{};
    GuiLoadFontWithColorRef arguments[3]{};
    GuiLoadFontWithColorRef result{};
};

inline constexpr GuiLoadFontWithColorCall gui_load_font_with_color_calls[] = {
    {gui_load_font_with_color_calls_load,
     3,
     {{gui_load_font_with_color_handler, 0}, {-1, 2305114913}, {-1, 4279246896}},
     {-1, 11}},
    {gui_load_font_with_color_calls_load,
     3,
     {{gui_load_font_with_color_handler, 0}, {-1, 0}, {-1, 0}},
     {-1, 4294967295}},
};
// End of reference cases yzgssxwptm.

// Reference cases, generated: set qwmhtvhwgx, 3 cases. Do not edit by hand.
enum GuiAddSoundRefBuffer : int8_t { gui_add_sound_ref_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiAddSoundRefRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiAddSoundRefCase {
    const char* name{};
    int32_t sound{};
    /// Index into gui_add_sound_ref_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiAddSoundRefCase gui_add_sound_ref_cases[] = {
    {"absent", 83, 0, 0},
    {"present", 83, 0, 1},
    {"zero arguments", 0, 1, 1},
};

enum GuiAddSoundRefCalled : uint8_t { gui_add_sound_ref_calls_retain };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiAddSoundRefCall {
    GuiAddSoundRefCalled called{};
    uint8_t argument_count{};
    GuiAddSoundRefRef arguments[2]{};
    GuiAddSoundRefRef result{};
};

inline constexpr GuiAddSoundRefCall gui_add_sound_ref_calls[] = {
    {gui_add_sound_ref_calls_retain, 2, {{gui_add_sound_ref_handler, 0}, {-1, 83}}, {-1, 0}},
    {gui_add_sound_ref_calls_retain, 2, {{gui_add_sound_ref_handler, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qwmhtvhwgx.

// Reference cases, generated: set tsmmnqpztr, 3 cases. Do not edit by hand.
enum GuiNotifySoundBuffer : int8_t { gui_notify_sound_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiNotifySoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiNotifySoundCase {
    const char* name{};
    int32_t sound{};
    /// Index into gui_notify_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiNotifySoundCase gui_notify_sound_cases[] = {
    {"absent", 83, 0, 0},
    {"present", 83, 0, 1},
    {"zero arguments", 0, 1, 1},
};

enum GuiNotifySoundCalled : uint8_t { gui_notify_sound_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiNotifySoundCall {
    GuiNotifySoundCalled called{};
    uint8_t argument_count{};
    GuiNotifySoundRef arguments[2]{};
    GuiNotifySoundRef result{};
};

inline constexpr GuiNotifySoundCall gui_notify_sound_calls[] = {
    {gui_notify_sound_calls_notify, 2, {{gui_notify_sound_handler, 0}, {-1, 83}}, {-1, 0}},
    {gui_notify_sound_calls_notify, 2, {{gui_notify_sound_handler, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tsmmnqpztr.

// Reference cases, generated: set gsgqwszkkw, 3 cases. Do not edit by hand.
enum GuiReadSoundIdBuffer : int8_t { gui_read_sound_id_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiReadSoundIdRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiReadSoundIdCase {
    const char* name{};
    uint32_t stream{};
    int32_t result{};
    /// Index into gui_read_sound_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiReadSoundIdCase gui_read_sound_id_cases[] = {
    {"absent", 2300802152u, -1, 0, 0},
    {"present", 2300802152u, 127, 0, 1},
    {"zero arguments", 0u, 0, 1, 1},
};

enum GuiReadSoundIdCalled : uint8_t { gui_read_sound_id_calls_read };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiReadSoundIdCall {
    GuiReadSoundIdCalled called{};
    uint8_t argument_count{};
    GuiReadSoundIdRef arguments[2]{};
    GuiReadSoundIdRef result{};
};

inline constexpr GuiReadSoundIdCall gui_read_sound_id_calls[] = {
    {gui_read_sound_id_calls_read,
     2,
     {{gui_read_sound_id_handler, 0}, {-1, 2300802152}},
     {-1, 127}},
    {gui_read_sound_id_calls_read, 2, {{gui_read_sound_id_handler, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gsgqwszkkw.

// Reference cases, generated: set gjrytrkkqv, 3 cases. Do not edit by hand.
enum GuiWriteSoundIdBuffer : int8_t { gui_write_sound_id_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiWriteSoundIdRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GuiWriteSoundIdCase {
    const char* name{};
    uint32_t stream{};
    int32_t sound{};
    /// Index into gui_write_sound_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GuiWriteSoundIdCase gui_write_sound_id_cases[] = {
    {"absent", 2300802152u, -1, 0, 0},
    {"present", 2300802152u, -1, 0, 1},
    {"zero arguments", 0u, 0, 1, 1},
};

enum GuiWriteSoundIdCalled : uint8_t { gui_write_sound_id_calls_write };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GuiWriteSoundIdCall {
    GuiWriteSoundIdCalled called{};
    uint8_t argument_count{};
    GuiWriteSoundIdRef arguments[3]{};
    GuiWriteSoundIdRef result{};
};

inline constexpr GuiWriteSoundIdCall gui_write_sound_id_calls[] = {
    {gui_write_sound_id_calls_write,
     3,
     {{gui_write_sound_id_handler, 0}, {-1, 2300802152}, {-1, 4294967295}},
     {-1, 0}},
    {gui_write_sound_id_calls_write,
     3,
     {{gui_write_sound_id_handler, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases gjrytrkkqv.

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

void check_window_at() {
    DesktopServiceHooks hooks{};
    hooks.window_at = [](void* context, KingdomsUiBlock& desktop, int32_t x, int32_t y) {
        return Invocation::record(
            context, &desktop, static_cast<uint32_t>(x), static_cast<uint32_t>(y)
        );
    };
    check_dispatch<KingdomsUiBlock>(
        gui_desktop_window_at_cases,
        gui_desktop_window_at_calls,
        hooks,
        [](auto* desktop, const auto& sample, const auto& operations) {
            OA_CHECK(
                gui_desktop_window_at(desktop, sample.x, sample.y, operations) == sample.result
            );
        }
    );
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

void check_sound_reference() {
    DesktopServiceHooks hooks{};
    hooks.add_sound_ref = [](void* context, KingdomsSoundHandler& sounds, int32_t sound) {
        Invocation::record(context, &sounds, static_cast<uint32_t>(sound));
    };
    check_dispatch<KingdomsSoundHandler>(
        gui_add_sound_ref_cases,
        gui_add_sound_ref_calls,
        hooks,
        [](auto* sounds, const auto& sample, const auto& operations) {
            gui_add_sound_ref(sounds, sample.sound, operations);
        }
    );
}

void check_sound_notification() {
    DesktopServiceHooks hooks{};
    hooks.notify_sound = [](void* context, KingdomsSoundHandler& sounds, int32_t sound) {
        Invocation::record(context, &sounds, static_cast<uint32_t>(sound));
    };
    check_dispatch<KingdomsSoundHandler>(
        gui_notify_sound_cases,
        gui_notify_sound_calls,
        hooks,
        [](auto* sounds, const auto& sample, const auto& operations) {
            gui_notify_sound(sounds, sample.sound, operations);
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

void check_sound_write() {
    DesktopServiceHooks hooks{};
    hooks.write_sound =
        [](void* context, KingdomsSoundHandler& sounds, oa_ref32 stream, int32_t sound) {
            Invocation::record(context, &sounds, stream, static_cast<uint32_t>(sound));
        };
    check_dispatch<KingdomsSoundHandler>(
        gui_write_sound_id_cases,
        gui_write_sound_id_calls,
        hooks,
        [](auto* sounds, const auto& sample, const auto& operations) {
            gui_write_sound_id(sounds, sample.stream, sample.sound, operations);
        }
    );
}

#ifndef _WIN32
template <typename Invoke>
void check_missing_operation(std::string_view message, Invoke invoke) {
    int descriptors[2]{};
    if (pipe(descriptors) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child == 0) {
        close(descriptors[0]);
        dup2(descriptors[1], STDERR_FILENO);
        close(descriptors[1]);
        invoke();
        _exit(0);
    }
    close(descriptors[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char buffer[128]{};
        const auto length = read(descriptors[0], buffer, sizeof buffer - 1);
        OA_CHECK(length > 0);
        OA_CHECK(std::string_view(buffer) == message);
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(descriptors[0]);
}

void check_required_operations() {
    KingdomsUiBlock desktop{};
    KingdomsFontHandler fonts{};
    KingdomsSoundHandler sounds{};
    check_missing_operation("not implemented: window_at\n", [&] {
        (void)gui_desktop_window_at(&desktop, 0, 0, {});
    });
    check_missing_operation("not implemented: load_font\n", [&] {
        (void)gui_load_font_with_color(&fonts, 0, 0, {});
    });
    check_missing_operation("not implemented: add_sound_ref\n", [&] {
        gui_add_sound_ref(&sounds, 0, {});
    });
    check_missing_operation("not implemented: notify_sound\n", [&] {
        gui_notify_sound(&sounds, 0, {});
    });
    check_missing_operation("not implemented: read_sound\n", [&] {
        (void)gui_read_sound_id(&sounds, 0, {});
    });
    check_missing_operation("not implemented: write_sound\n", [&] {
        gui_write_sound_id(&sounds, 0, 0, {});
    });
}
#endif

} // namespace

int main() {
    check_window_at();
    check_font_load();
    check_sound_reference();
    check_sound_notification();
    check_sound_read();
    check_sound_write();
#ifndef _WIN32
    check_required_operations();
#endif
    return oa::test::check_exit_status();
}
