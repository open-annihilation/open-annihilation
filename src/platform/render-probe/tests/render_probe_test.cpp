// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The render probe's pure tables: the software and virtual rasteriser names,
// matched in any letter case as parts of the names drivers give; the
// Microsoft Basic Render Driver's identifiers; the drivers that report a
// fixed texture limit; the classification and cleaning of what a driver
// reports; the drivers that need their adapter read, the one driver that
// may be accelerated on Windows before Vista, loses its device in ordinary
// use and resets it at each change of the wait for the display, and the
// class the accelerated tier has been run on; what describe reads, through
// a stand-in reader, for each renderer and each choice of reading; the
// video drivers whose windows have a framebuffer of their own; and a
// Direct3D 9 device's answers read as its states. Then SDL's software
// renderer on the dummy video driver, described as the game describes it,
// and its device state, unknown; and the adapter of a graphics device,
// where the video driver can make one. A Vulkan memory budget summed over
// the device-local heaps, and no memory read without an adapter; where the
// video driver can make a graphics device or a Metal renderer, their
// memory read on Apple systems, and the device's allocations counted in it.
// On Windows, the test's own executable, which links the probe and SDL,
// imports no graphics library.
// where the video driver can make one. On Windows, the test's own
// executable, which links the probe and SDL, imports no graphics library.
// The graphics card row's list made from what a system lists: software
// rasterisers left out, a virtual machine's adapter kept, a card listed
// twice named once; the machine's own list; and a graphics device made
// with each preference for a card. What the Graphics card choice asks of
// the environment on Linux, for each machine's cards and each choice,
// through a stand-in for the process's environment, and the card an
// adapter's name is.
#include "oa/platform/render_probe/gpu_environment.hpp"
#include "oa/platform/render_probe/graphics_cards.hpp"
#include "oa/platform/render_probe.hpp"

#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace oa::platform::render_probe;

/// The Microsoft Basic Render Driver's PCI vendor and device identifiers.
constexpr uint32_t kBasicRenderVendor = 0x1414;
constexpr uint32_t kBasicRenderDevice = 0x008C;
/// A Direct3D 9 failure that is not a lost device (D3DERR_DRIVERINTERNALERROR).
constexpr int32_t kOtherDeviceFailure = static_cast<int32_t>(0x88760827);
/// A success code other than D3D_OK.
constexpr int32_t kOtherSuccess = 1;
/// Another Microsoft adapter's device identifier, which is no rasteriser.
constexpr uint32_t kOtherMicrosoftDevice = 0x008E;
/// PCI vendor identifiers of real graphics cards.
constexpr uint32_t kNvidiaVendor = 0x10DE;
constexpr uint32_t kIntelVendor = 0x8086;
/// A device identifier of a real graphics card.
constexpr uint32_t kCardDevice = 0x2503;

/// Names drivers give for rasterisers that draw on the processor, and for
/// drivers layered over one.
constexpr std::array<std::string_view, 14> kProcessorNames{
    "llvmpipe (LLVM 15.0.7, 256 bits)",
    "zink Vulkan 1.3(llvmpipe (LLVM 15.0.7, 256 bits) (MESA_LLVMPIPE))",
    "virgl (LLVMPIPE (LLVM 12.0.0, 256 bits))",
    "D3D12 (Microsoft Basic Render Driver)",
    "Microsoft Basic Render Driver",
    "softpipe",
    "lavapipe",
    "Mesa X11 swrast",
    "Software Rasterizer",
    "Google SwiftShader",
    "SwiftShader Device (Subzero)",
    "GDI Generic",
    "Apple Software Renderer",
    "LLVMPIPE",
};

/// Names drivers give for virtual machines' adapters.
constexpr std::array<std::string_view, 6> kVirtualNames{
    "VirtualBox Graphics Adapter (WDDM)",
    "VMware SVGA 3D",
    "SVGA3D; build: RELEASE;  LLVM;",
    "Chromium",
    "VMWARE",
    "virtualbox",
};

/// Names drivers give for real graphics cards, and for adapters that draw
/// on a real card although they run in a virtual machine.
constexpr std::array<std::string_view, 9> kCardNames{
    "NVIDIA GeForce RTX 3060",
    "AMD Radeon RX 6800 XT",
    "Intel(R) UHD Graphics 620",
    "Mesa Intel(R) UHD Graphics 620 (KBL GT2)",
    "Apple M2",
    "AMD Radeon Pro 5500M OpenGL Engine",
    "Parallels Display Adapter (WDDM)",
    "V3D 4.2",
    "",
};

/// Every name of the software and virtual rasteriser list, in any letter
/// case, and the Basic Render Driver's identifiers.
void test_rasteriser_names() {
    for (const auto name : kProcessorNames) {
        OA_CHECK(names_software_rasteriser(name, 0, 0));
        OA_CHECK(!names_virtual_adapter(name));
    }
    for (const auto name : kVirtualNames) {
        OA_CHECK(names_software_rasteriser(name, 0, 0));
        OA_CHECK(names_virtual_adapter(name));
    }
    for (const auto name : kCardNames) {
        OA_CHECK(!names_software_rasteriser(name, kNvidiaVendor, kCardDevice));
        OA_CHECK(!names_virtual_adapter(name));
    }
    // WARP, whatever name its description gives.
    OA_CHECK(names_software_rasteriser("", kBasicRenderVendor, kBasicRenderDevice));
    OA_CHECK(names_software_rasteriser("Some adapter", kBasicRenderVendor, kBasicRenderDevice));
    OA_CHECK(!names_software_rasteriser("Some adapter", kBasicRenderVendor, kOtherMicrosoftDevice));
    OA_CHECK(!names_software_rasteriser("Some adapter", kIntelVendor, kBasicRenderDevice));
    // VirtualBox's older pass-through by its OpenGL vendor string alone.
    OA_CHECK(vendor_names_virtual_adapter("Humper"));
    OA_CHECK(vendor_names_virtual_adapter("HUMPER"));
    OA_CHECK(!vendor_names_virtual_adapter("NVIDIA Corporation"));
    OA_CHECK(!vendor_names_virtual_adapter("Mesa"));
    // A vendor string is matched for humper only: Mesa's software
    // rasterisers name a virtual machine's maker as their vendor.
    OA_CHECK(!vendor_names_virtual_adapter("VMware, Inc."));
}

/// SDL reports a fixed texture limit for vulkan and gpu, and the device's
/// own for every other driver, its software renderer included; the names
/// are matched as SDL gives them.
void test_fixed_texture_limit() {
    OA_CHECK(reports_fixed_texture_limit("vulkan"));
    OA_CHECK(reports_fixed_texture_limit("gpu"));
    for (const std::string_view renderer :
         {"software", "opengl", "opengles2", "direct3d", "direct3d11", "direct3d12", "metal", ""})
        OA_CHECK(!reports_fixed_texture_limit(renderer));
    OA_CHECK(!reports_fixed_texture_limit("Vulkan"));
    OA_CHECK(!reports_fixed_texture_limit("gpu "));
}

/// direct3d12, vulkan and gpu need their adapter read, in SDL's own
/// spelling; no other driver does.
void test_adapter_needed() {
    for (const std::string_view renderer : {"direct3d12", "vulkan", "gpu"})
        OA_CHECK(adapter_needed(renderer));
    for (const std::string_view renderer :
         {"software", "opengl", "opengles2", "direct3d", "direct3d11", "metal", "", "Vulkan"})
        OA_CHECK(!adapter_needed(renderer));
}

/// The class the accelerated tier has been run on is this build's own
/// system and architecture with one driver; software never is, and an ARM
/// processor of Apple's is never untried.
void test_run_class() {
    OA_CHECK(!accelerated_tier_run("software"));
    OA_CHECK(!accelerated_tier_run(""));
    OA_CHECK(!accelerated_tier_run("opengl"));
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
    OA_CHECK(accelerated_tier_run("metal"));
    OA_CHECK(!accelerated_tier_run("direct3d11"));
    OA_CHECK(!untried_arm_processor());
#elif defined(__APPLE__)
    OA_CHECK(!accelerated_tier_run("metal"));
    OA_CHECK(!untried_arm_processor());
#elif defined(_WIN32) &&                                                                           \
    (defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)) &&           \
    !defined(_M_ARM64EC)
    // Both the x86 and the x64 Windows packages have been run on direct3d11.
    OA_CHECK(accelerated_tier_run("direct3d11"));
    OA_CHECK(!accelerated_tier_run("direct3d"));
    OA_CHECK(!accelerated_tier_run("direct3d12"));
    OA_CHECK(!accelerated_tier_run("metal"));
#endif
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    OA_CHECK(!untried_arm_processor());
#endif
}

/// On Windows before Vista only direct3d, SDL's Direct3D 9 renderer, may be
/// accelerated, in SDL's own spelling.
void test_capable_before_vista() {
    OA_CHECK(capable_before_vista("direct3d"));
    for (const std::string_view renderer :
         {"opengl",
          "opengles2",
          "direct3d11",
          "direct3d12",
          "software",
          "vulkan",
          "gpu",
          "",
          "Direct3D",
          "direct3d "})
        OA_CHECK(!capable_before_vista(renderer));
}

/// Only direct3d, SDL's Direct3D 9 renderer, loses its device in ordinary
/// use, in SDL's own spelling.
void test_loses_device_in_ordinary_use() {
    OA_CHECK(loses_device_in_ordinary_use("direct3d"));
    for (const std::string_view renderer :
         {"opengl", "direct3d11", "direct3d12", "vulkan", "metal", "software", "", "Direct3D"})
        OA_CHECK(!loses_device_in_ordinary_use(renderer));
}

/// Only direct3d, SDL's Direct3D 9 renderer, resets its device at each
/// change of the wait for the display, in SDL's own spelling.
void test_vertical_sync_resets_device() {
    OA_CHECK(vertical_sync_resets_device("direct3d"));
    for (const std::string_view renderer :
         {"opengl", "direct3d11", "direct3d12", "vulkan", "metal", "software", "", "Direct3D"})
        OA_CHECK(!vertical_sync_resets_device(renderer));
}

/// What a stand-in reader gives describe_reported, and how often it was
/// asked.
struct StandInAdapter {
    bool answer{};           ///< what the reader returns
    std::string_view name{}; ///< the adapter's name it gives
    uint32_t device_limit{}; ///< the device's texture limit it gives; 0 for none
    bool software_flag{};    ///< the software flag it gives
    int reads{};             ///< how often it was asked
};

/// Reads a StandInAdapter into the facts, as a graphics interface's reader
/// would.
///
/// @param context the StandInAdapter
/// @param[in,out] facts the facts
/// @return the stand-in's answer
bool read_stand_in(void* context, AdapterFacts& facts) {
    auto* adapter = static_cast<StandInAdapter*>(context);
    ++adapter->reads;
    facts.adapter = adapter->name;
    facts.device_texture_limit = adapter->device_limit;
    facts.software_flag = adapter->software_flag;
    return adapter->answer;
}

/// What describe reads for a renderer other than SDL's software one: with
/// AdapterRead::skip, nothing, whatever the renderer, and SDL's report of
/// the texture limit alone; with AdapterRead::read, the adapter, named,
/// classified and with the device's limit, or unknown where the reader
/// fails or names nothing; and for SDL's software renderer never the
/// reader, which has no adapter to read. The limits are kept as reported
/// and read.
void test_describe_reported() {
    constexpr int64_t kFixedReport = 16384;
    constexpr uint32_t kDeviceLimit = 4096;
    StandInAdapter card{true, "NVIDIA GeForce RTX 3060", kDeviceLimit, false, 0};
    const AdapterReader reader{&card, read_stand_in};
    // Skipped: the reader is never asked, and the adapter and the device's
    // limit are empty.
    AdapterFacts facts =
        describe_reported("vulkan", "x11", kFixedReport, AdapterRead::skip, reader);
    OA_CHECK(card.reads == 0);
    OA_CHECK(facts.renderer == "vulkan");
    OA_CHECK(facts.video_driver == "x11");
    OA_CHECK(facts.adapter_state == AdapterState::skipped);
    OA_CHECK(facts.adapter.empty());
    OA_CHECK(facts.reported_texture_limit == kFixedReport);
    OA_CHECK(facts.device_texture_limit == 0);
    OA_CHECK(!software_or_virtual(facts));
    facts = describe_reported("gpu", "cocoa", kFixedReport, AdapterRead::skip, reader);
    OA_CHECK(card.reads == 0);
    OA_CHECK(facts.adapter_state == AdapterState::skipped);
    OA_CHECK(facts.reported_texture_limit == kFixedReport);
    OA_CHECK(facts.device_texture_limit == 0);
    facts = describe_reported("direct3d11", "windows", kFixedReport, AdapterRead::skip, reader);
    OA_CHECK(card.reads == 0);
    OA_CHECK(facts.adapter_state == AdapterState::skipped);
    OA_CHECK(facts.reported_texture_limit == kFixedReport);
    // Read: the card's name, cleaned, and its own texture limit.
    card.name = " NVIDIA GeForce RTX 3060\n";
    facts = describe_reported("vulkan", "x11", kFixedReport, AdapterRead::read, reader);
    OA_CHECK(card.reads == 1);
    OA_CHECK(facts.adapter_state == AdapterState::read);
    OA_CHECK(facts.adapter == "NVIDIA GeForce RTX 3060");
    OA_CHECK(facts.reported_texture_limit == kFixedReport);
    OA_CHECK(facts.device_texture_limit == kDeviceLimit);
    OA_CHECK(!software_or_virtual(facts));
    // A software rasteriser by name, and by the interface's flag.
    StandInAdapter lavapipe{true, "llvmpipe (LLVM 15.0.7, 256 bits)", 0, false, 0};
    facts = describe_reported(
        "vulkan", "x11", kFixedReport, AdapterRead::read, AdapterReader{&lavapipe, read_stand_in}
    );
    OA_CHECK(facts.adapter_state == AdapterState::read);
    OA_CHECK(facts.software_rasteriser);
    OA_CHECK(facts.device_texture_limit == 0);
    StandInAdapter flagged{true, "Some adapter", 0, true, 0};
    facts = describe_reported(
        "direct3d12",
        "windows",
        kFixedReport,
        AdapterRead::read,
        AdapterReader{&flagged, read_stand_in}
    );
    OA_CHECK(facts.software_rasteriser);
    // Unknown where the reader fails, where its name cleans to nothing, and
    // where there is no reader.
    StandInAdapter failing{false, "", 0, false, 0};
    facts = describe_reported(
        "gpu", "x11", kFixedReport, AdapterRead::read, AdapterReader{&failing, read_stand_in}
    );
    OA_CHECK(failing.reads == 1);
    OA_CHECK(facts.adapter_state == AdapterState::unknown);
    OA_CHECK(facts.reported_texture_limit == kFixedReport);
    OA_CHECK(facts.device_texture_limit == 0);
    StandInAdapter blank{true, " \t ", 0, false, 0};
    facts = describe_reported(
        "opengl", "x11", kFixedReport, AdapterRead::read, AdapterReader{&blank, read_stand_in}
    );
    OA_CHECK(facts.adapter_state == AdapterState::unknown);
    OA_CHECK(facts.adapter.empty());
    facts = describe_reported("metal", "cocoa", kFixedReport, AdapterRead::read, AdapterReader{});
    OA_CHECK(facts.adapter_state == AdapterState::unknown);
    // SDL's software renderer: no adapter, read or not, and no limit.
    card.reads = 0;
    for (const AdapterRead read : {AdapterRead::read, AdapterRead::skip}) {
        facts = describe_reported("software", "dummy", 0, read, reader);
        OA_CHECK(facts.adapter_state == AdapterState::none);
        OA_CHECK(facts.reported_texture_limit == 0);
        OA_CHECK(facts.device_texture_limit == 0);
        OA_CHECK(facts.software_rasteriser);
    }
    OA_CHECK(card.reads == 0);
}

/// The classification of facts as describe fills them.
void test_classify() {
    AdapterFacts card{};
    card.renderer = "direct3d11";
    card.adapter = "NVIDIA GeForce RTX 3060";
    card.vendor_id = kNvidiaVendor;
    card.device_id = kCardDevice;
    classify(card);
    OA_CHECK(!card.software_rasteriser);
    OA_CHECK(!card.virtual_adapter);
    OA_CHECK(!software_or_virtual(card));
    // DXGI's software flag, and a Vulkan device of CPU type, as described.
    AdapterFacts flagged = card;
    flagged.software_flag = true;
    classify(flagged);
    OA_CHECK(flagged.software_rasteriser);
    OA_CHECK(software_or_virtual(flagged));
    // WARP by its identifiers.
    AdapterFacts warp{};
    warp.renderer = "direct3d12";
    warp.adapter = "Some adapter";
    warp.vendor_id = kBasicRenderVendor;
    warp.device_id = kBasicRenderDevice;
    classify(warp);
    OA_CHECK(warp.software_rasteriser);
    // A virtual machine's adapter, by name and by vendor string.
    AdapterFacts virtual_card{};
    virtual_card.renderer = "direct3d";
    virtual_card.adapter = "VMware SVGA 3D";
    classify(virtual_card);
    OA_CHECK(virtual_card.virtual_adapter);
    OA_CHECK(!virtual_card.software_rasteriser);
    OA_CHECK(software_or_virtual(virtual_card));
    AdapterFacts humper{};
    humper.renderer = "opengl";
    humper.adapter = "Chromium";
    humper.vendor = "Humper";
    classify(humper);
    OA_CHECK(humper.virtual_adapter);
    AdapterFacts humper_vendor{};
    humper_vendor.renderer = "opengl";
    humper_vendor.adapter = "Some renderer";
    humper_vendor.vendor = "Humper";
    classify(humper_vendor);
    OA_CHECK(humper_vendor.virtual_adapter);
    // llvmpipe whose vendor string names a virtual machine's maker is a
    // software rasteriser, not a virtual adapter.
    AdapterFacts llvmpipe{};
    llvmpipe.renderer = "opengl";
    llvmpipe.adapter = "llvmpipe (LLVM 15.0.7, 256 bits)";
    llvmpipe.vendor = "VMware, Inc.";
    classify(llvmpipe);
    OA_CHECK(llvmpipe.software_rasteriser);
    OA_CHECK(!llvmpipe.virtual_adapter);
    // SDL's software renderer draws on the processor, whatever else is set.
    AdapterFacts software{};
    software.renderer = "software";
    classify(software);
    OA_CHECK(software.software_rasteriser);
    // Wine alone makes any adapter virtual.
    AdapterFacts wine = card;
    wine.wine = true;
    classify(wine);
    OA_CHECK(!wine.software_rasteriser);
    OA_CHECK(software_or_virtual(wine));
}

/// Control characters become spaces, the ends are trimmed, and a long name
/// is cut at the limit without splitting a character.
void test_clean_name() {
    OA_CHECK(clean_name("  Apple M2 \n") == "Apple M2");
    OA_CHECK(clean_name("Radeon\tRX\x01 6800") == "Radeon RX  6800");
    OA_CHECK(clean_name("") == "");
    OA_CHECK(clean_name(" \t\r\n") == "");
    const std::string long_name(adapter_name_limit + 20, 'x');
    OA_CHECK(clean_name(long_name).size() == adapter_name_limit);
    // A two-byte character across the limit is left out whole.
    std::string split(adapter_name_limit - 1, 'x');
    split += "\xc3\xa9";
    OA_CHECK(clean_name(split).size() == adapter_name_limit - 1);
}

/// The video drivers whose windows have a framebuffer of their own, in any
/// letter case, and those that present the software renderer through a
/// hardware render driver.
void test_native_window_framebuffer() {
    OA_CHECK(native_window_framebuffer("windows"));
    OA_CHECK(native_window_framebuffer("x11"));
    OA_CHECK(native_window_framebuffer("dummy"));
    OA_CHECK(native_window_framebuffer("offscreen"));
    OA_CHECK(native_window_framebuffer("X11"));
    OA_CHECK(native_window_framebuffer("Windows"));
    OA_CHECK(!native_window_framebuffer("cocoa"));
    OA_CHECK(!native_window_framebuffer("wayland"));
    OA_CHECK(!native_window_framebuffer("kmsdrm"));
    OA_CHECK(!native_window_framebuffer(""));
    OA_CHECK(!native_window_framebuffer("x1"));
    OA_CHECK(!native_window_framebuffer("dummy2"));
}

/// SDL's software renderer on the dummy video driver: its name, no adapter
/// to read, no texture limit, and a software rasteriser; asked to skip the
/// adapter, the same. A null renderer gives empty facts.
void test_software_renderer() {
    const AdapterFacts none = describe(nullptr, AdapterRead::read);
    OA_CHECK(none.renderer.empty());
    OA_CHECK(none.adapter_state == AdapterState::skipped);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    constexpr int kWindowWidth = 64;
    constexpr int kWindowHeight = 48;
    SDL_Window* window = SDL_CreateWindow("render probe test", kWindowWidth, kWindowHeight, 0);
    OA_CHECK(window != nullptr);
    SDL_Renderer* renderer =
        window != nullptr ? SDL_CreateRenderer(window, software_renderer.data()) : nullptr;
    OA_CHECK(renderer != nullptr);
    if (renderer != nullptr) {
        const AdapterFacts facts = describe(renderer, AdapterRead::read);
        OA_CHECK(facts.renderer == software_renderer);
        OA_CHECK(facts.video_driver == std::string_view(SDL_GetCurrentVideoDriver()));
        OA_CHECK(facts.adapter_state == AdapterState::none);
        OA_CHECK(facts.adapter.empty());
        OA_CHECK(facts.reported_texture_limit == 0);
        OA_CHECK(facts.device_texture_limit == 0);
        OA_CHECK(facts.software_rasteriser);
        OA_CHECK(software_or_virtual(facts));
        const AdapterFacts skipped = describe(renderer, AdapterRead::skip);
        OA_CHECK(skipped.renderer == software_renderer);
        OA_CHECK(skipped.adapter_state == AdapterState::none);
        OA_CHECK(skipped.reported_texture_limit == 0);
        SDL_DestroyRenderer(renderer);
    }
    if (window != nullptr)
        SDL_DestroyWindow(window);
    SDL_Quit();
}

/// No device names no adapter. Where SDL's video driver can make a graphics
/// device, the device's adapter is the name SDL gives it from SDL 3.4,
/// cleaned. On the dummy video driver the test runs on, which makes none,
/// that part is skipped; run by hand on a Mac's own driver it names the
/// Metal device.
void test_gpu_device_adapter() {
    OA_CHECK(gpu_device_adapter(nullptr).empty());
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    SDL_GPUDevice* device =
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (device == nullptr) {
        std::printf("no graphics device on this video driver: %s\n", SDL_GetError());
    } else {
        const std::string adapter = gpu_device_adapter(device);
        const char* driver = SDL_GetGPUDeviceDriver(device);
        std::printf("graphics device: %s (%s)\n", adapter.c_str(), driver != nullptr ? driver : "");
#if SDL_VERSION_ATLEAST(3, 4, 0)
        OA_CHECK(!adapter.empty());
        OA_CHECK(adapter == clean_name(adapter));
#else
        OA_CHECK(adapter.empty());
#endif
        SDL_DestroyGPUDevice(device);
    }
    SDL_Quit();
}

/// A Vulkan memory budget summed over the device-local heaps alone: the
/// usage and the budget of each heap whose flags hold bit 0, whatever its
/// other bits; heaps past the shortest span left out; nothing read without a
/// device-local heap or where their budget is 0.
void test_sum_device_local_heaps() {
    constexpr uint64_t kMegabyte = uint64_t{1} << 20U;
    // A discrete card: its own memory, then the system's memory it can reach.
    const std::array<uint32_t, 2> card_flags{1, 0};
    const std::array<uint64_t, 2> card_usage{700 * kMegabyte, 40 * kMegabyte};
    const std::array<uint64_t, 2> card_budget{7500 * kMegabyte, 16000 * kMegabyte};
    VideoMemory memory = sum_device_local_heaps(card_flags, card_usage, card_budget);
    OA_CHECK(memory.read);
    OA_CHECK(memory.used == 700 * kMegabyte);
    OA_CHECK(memory.available == 7500 * kMegabyte);
    OA_CHECK(!memory.unified);
    // Two device-local heaps, one with the multi-instance bit (2) as well,
    // around a heap of the system's memory.
    const std::array<uint32_t, 3> split_flags{1, 0, 3};
    const std::array<uint64_t, 3> split_usage{100, 50, 200};
    const std::array<uint64_t, 3> split_budget{1000, 500, 2000};
    memory = sum_device_local_heaps(split_flags, split_usage, split_budget);
    OA_CHECK(memory.read && memory.used == 300 && memory.available == 3000);
    // Spans of different lengths: only the heaps all three hold.
    memory = sum_device_local_heaps(
        split_flags, std::span(split_usage).first(1), std::span(split_budget)
    );
    OA_CHECK(memory.read && memory.used == 100 && memory.available == 1000);
    memory = sum_device_local_heaps({}, split_usage, split_budget);
    OA_CHECK(!memory.read && memory.used == 0 && memory.available == 0);
    // No device-local heap, or no budget, reads nothing.
    const std::array<uint32_t, 2> host_flags{0, 0};
    OA_CHECK(!sum_device_local_heaps(host_flags, card_usage, card_budget).read);
    const std::array<uint64_t, 2> no_budget{0, 0};
    memory = sum_device_local_heaps(card_flags, card_usage, no_budget);
    OA_CHECK(!memory.read && memory.used == 0 && memory.available == 0);
}

/// No renderer and no device read no memory, and neither does SDL's
/// software renderer, which has no adapter.
void test_no_video_memory() {
    OA_CHECK(!renderer_video_memory(nullptr).read);
    OA_CHECK(!gpu_device_video_memory(nullptr).read);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    constexpr int kWindowWidth = 64;
    constexpr int kWindowHeight = 48;
    SDL_Window* window = SDL_CreateWindow("render probe test", kWindowWidth, kWindowHeight, 0);
    SDL_Renderer* renderer =
        window != nullptr ? SDL_CreateRenderer(window, software_renderer.data()) : nullptr;
    OA_CHECK(renderer != nullptr);
    if (renderer != nullptr) {
        const VideoMemory memory = renderer_video_memory(renderer);
        OA_CHECK(!memory.read && memory.used == 0 && memory.available == 0);
        SDL_DestroyRenderer(renderer);
    }
    if (window != nullptr)
        SDL_DestroyWindow(window);
    SDL_Quit();
}

/// Prints memory figures as the test reads them.
///
/// @param what what was read
/// @param memory the figures
void print_memory(const char* what, const VideoMemory& memory) {
    constexpr uint64_t kMegabyte = uint64_t{1} << 20U;
    std::printf(
        "%s: read %d, %llu MB used of %llu, unified %d\n",
        what,
        memory.read ? 1 : 0,
        static_cast<unsigned long long>(memory.used / kMegabyte),
        static_cast<unsigned long long>(memory.available / kMegabyte),
        memory.unified ? 1 : 0
    );
}

/// Where the video driver can make a graphics device, its memory: on Apple
/// systems read, with a working set, shared with the system on Apple's own
/// processors, and a 64 MB texture the device makes counted in what it
/// uses. On the dummy video driver the test runs on, which makes no device,
/// it is skipped; run by hand on a Mac's own driver it reads the Metal
/// device. Elsewhere the figures are printed, not checked: whether the
/// driver gives them depends on the machine.
void test_gpu_device_video_memory() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    SDL_GPUDevice* device = SDL_CreateGPUDevice(
        SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL,
        false,
        nullptr
    );
    if (device == nullptr) {
        std::printf("no graphics device on this video driver: %s\n", SDL_GetError());
        SDL_Quit();
        return;
    }
    const VideoMemory before = gpu_device_video_memory(device);
    print_memory("graphics device memory", before);
    // A 4096 by 4096 texture of four bytes a texel: 64 MB.
    constexpr uint32_t kSide = 4096;
    constexpr uint64_t kTextureBytes = uint64_t{kSide} * kSide * 4;
    SDL_GPUTextureCreateInfo texture_info{};
    texture_info.type = SDL_GPU_TEXTURETYPE_2D;
    texture_info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    texture_info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    texture_info.width = kSide;
    texture_info.height = kSide;
    texture_info.layer_count_or_depth = 1;
    texture_info.num_levels = 1;
    SDL_GPUTexture* texture = SDL_CreateGPUTexture(device, &texture_info);
    const VideoMemory with_texture = gpu_device_video_memory(device);
    print_memory("with a 64 MB texture", with_texture);
#if defined(__APPLE__)
    OA_CHECK(before.read);
    OA_CHECK(before.available > 0);
#if defined(__aarch64__) || defined(__arm64__)
    OA_CHECK(before.unified);
#endif
    OA_CHECK(texture != nullptr);
    OA_CHECK(with_texture.read);
    OA_CHECK(with_texture.used >= before.used + kTextureBytes / 2);
#else
    static_cast<void>(kTextureBytes);
#endif
    if (texture != nullptr)
        SDL_ReleaseGPUTexture(device, texture);
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
}

/// Where the video driver can make a Metal renderer, its memory read: the
/// same figures as the system's Metal device of its adapter's name. On the
/// dummy video driver, and on other systems, it is skipped.
void test_metal_renderer_video_memory() {
#if defined(__APPLE__)
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    constexpr int kWindowWidth = 64;
    constexpr int kWindowHeight = 48;
    SDL_Window* window =
        SDL_CreateWindow("render probe test", kWindowWidth, kWindowHeight, SDL_WINDOW_HIDDEN);
    SDL_Renderer* renderer = window != nullptr ? SDL_CreateRenderer(window, "metal") : nullptr;
    if (renderer == nullptr) {
        std::printf("no Metal renderer on this video driver: %s\n", SDL_GetError());
    } else {
        const VideoMemory memory = renderer_video_memory(renderer);
        print_memory("Metal renderer memory", memory);
        OA_CHECK(memory.read);
        OA_CHECK(memory.available > 0);
        SDL_DestroyRenderer(renderer);
    }
    if (window != nullptr)
        SDL_DestroyWindow(window);
    SDL_Quit();
#endif
}

/// The row's list: an adapter marked as drawing on the processor, a
/// software rasteriser and the Microsoft Basic Render Driver are left out;
/// a virtual machine's adapter stays; the same card listed twice is named
/// once, two cards of one name with other identifiers twice; names are
/// cleaned, and one that cleans to nothing is left out.
void test_card_list() {
    const std::vector<ListedCard> listed{
        {"  Intel(R) UHD Graphics 630 ", 0x8086, 0x3e9b, false},
        {"NVIDIA GeForce RTX 3060 Laptop GPU", 0x10de, 0x2520, false},
        {"Microsoft Basic Render Driver", 0x1414, 0x008c, true},
        {"llvmpipe (LLVM 15.0.7, 256 bits)", 0x10005, 0, false},
        {"Some adapter", 0x1234, 0x5678, true},
        {"NVIDIA GeForce RTX 3060 Laptop GPU", 0x10de, 0x2520, false},
        {"\t\n", 0x1, 0x2, false},
    };
    const GraphicsCardList list = card_list(listed);
    OA_CHECK(list.listed);
    const std::vector<std::string> wanted{
        "Intel(R) UHD Graphics 630", "NVIDIA GeForce RTX 3060 Laptop GPU"
    };
    OA_CHECK(list.names == wanted);
    OA_CHECK(!list.single());
    // Each card kept brings its identifiers and kind, in the same order.
    OA_CHECK(list.identities.size() == 2);
    OA_CHECK(list.identities[0].vendor_id == 0x8086 && list.identities[0].device_id == 0x3e9b);
    OA_CHECK(list.identities[0].kind == CardKind::unknown);
    OA_CHECK(list.identities[1].vendor_id == 0x10de && list.identities[1].device_id == 0x2520);
    const std::vector<ListedCard> kinds{
        {"Integrated", 0x1002, 0x1636, false, CardKind::integrated},
        {"Discrete", 0x1002, 0x73df, false, CardKind::discrete},
    };
    const GraphicsCardList kinded = card_list(kinds);
    OA_CHECK(kinded.identities.size() == 2);
    OA_CHECK(kinded.identities[0].kind == CardKind::integrated);
    OA_CHECK(kinded.identities[1].kind == CardKind::discrete);
    // The Basic Render Driver is known by its identifiers too.
    const std::vector<ListedCard> renamed{{"Renamed", 0x1414, 0x008c, false}};
    OA_CHECK(card_list(renamed).names.empty());
    const std::vector<ListedCard> virtual_machine{{"VMware SVGA 3D", 0x15ad, 0x0405, false}};
    const GraphicsCardList one = card_list(virtual_machine);
    OA_CHECK(one.single() && one.names.front() == "VMware SVGA 3D");
    const std::vector<ListedCard> twins{
        {"AMD Radeon Pro W6800", 0x1002, 0x73a3, false},
        {"AMD Radeon Pro W6800", 0x1002, 0x73a5, false}
    };
    OA_CHECK(card_list(twins).names.size() == 2);
    // A list that was never read locks nothing.
    const GraphicsCardList unread{{"Apple M2"}, false};
    OA_CHECK(!unread.single());
    OA_CHECK(card_list({}).listed);
}

/// A stand-in for the process's environment and libraries.
struct FakeEnvironment {
    std::set<std::string> variables{};                          ///< the variables the process has
    std::set<std::string> loadable{};                           ///< the libraries that load
    std::vector<std::pair<std::string, std::string>> set_calls; ///< what was asked to be set
    int loads_asked{}; ///< how many libraries were asked about
};

/// Returns hooks over a stand-in environment. Setting a variable the
/// stand-in has leaves it, as the process's setenv does without overwrite.
///
/// @param fake the stand-in
/// @return the hooks, valid while the stand-in is
EnvironmentHooks hooks_over(FakeEnvironment& fake) {
    EnvironmentHooks hooks;
    hooks.context = &fake;
    hooks.is_set = [](void* context, std::string_view name) {
        return static_cast<FakeEnvironment*>(context)->variables.count(std::string(name)) != 0;
    };
    hooks.set = [](void* context, std::string_view name, std::string_view value) {
        auto& self = *static_cast<FakeEnvironment*>(context);
        self.set_calls.emplace_back(name, value);
        self.variables.insert(std::string(name));
    };
    hooks.can_load = [](void* context, std::string_view library) {
        auto& self = *static_cast<FakeEnvironment*>(context);
        ++self.loads_asked;
        return self.loadable.count(std::string(library)) != 0;
    };
    return hooks;
}

/// Returns the variables of a request as "NAME=value" texts, in order.
///
/// @param asked what the choice asked of the environment
/// @return the variables to set
std::vector<std::string> assignments(const GpuEnvironment& asked) {
    std::vector<std::string> texts;
    for (const EnvironmentVariable& variable : asked.to_set)
        texts.push_back(variable.name + "=" + variable.value);
    return texts;
}

/// A laptop's Radeon built into the processor, as Vulkan lists it.
const ListedCard radeon_integrated{
    "AMD Radeon Graphics (RADV RENOIR)", 0x1002, 0x1636, false, CardKind::integrated
};
/// A laptop's separate Radeon.
const ListedCard radeon_discrete{
    "AMD Radeon RX 6700M (RADV NAVI22)", 0x1002, 0x73df, false, CardKind::discrete
};
/// A laptop's separate NVIDIA card.
const ListedCard nvidia_discrete{
    "NVIDIA GeForce RTX 3060 Laptop GPU", 0x10de, 0x2520, false, CardKind::discrete
};
/// A laptop's Intel graphics built into the processor.
const ListedCard intel_integrated{
    "Intel(R) Xe Graphics (TGL GT2)", 0x8086, 0x9a49, false, CardKind::integrated
};

/// What the Graphics card choice asks of the environment on Linux: nothing
/// for Automatic, for fewer than two cards (one, software only, a list not
/// read, a virtual machine's with another) and for no card of the kind;
/// DRI_PRIME 0 for the least power; for the fastest, NVIDIA's offload
/// variables where its GLX library loads and the vendor and device
/// identifiers for Mesa otherwise and for every other maker; a variable the
/// process has left as it is; and the library asked about only when its
/// answer matters.
void test_gpu_environment() {
    const std::optional<bool> fastest{false};
    const std::optional<bool> least_power{true};
    const std::vector<std::string> nvidia_offload{
        "__NV_PRIME_RENDER_OFFLOAD=1",
        "__GLX_VENDOR_LIBRARY_NAME=nvidia",
        "__VK_LAYER_NV_optimus=NVIDIA_only"
    };

    // A Radeon built in and an NVIDIA card: the fastest is NVIDIA's own
    // offload with its library, and Mesa's with identifiers without.
    const GraphicsCardList hybrid = card_list(std::vector{radeon_integrated, nvidia_discrete});
    FakeEnvironment with_library;
    with_library.loadable.insert(std::string(nvidia_glx_library));
    GpuEnvironment asked = linux_gpu_environment(fastest, hybrid, hooks_over(with_library));
    OA_CHECK(asked.card == std::optional<std::size_t>{1});
    OA_CHECK(assignments(asked) == nvidia_offload);
    OA_CHECK(asked.kept.empty());
    FakeEnvironment without_library;
    asked = linux_gpu_environment(fastest, hybrid, hooks_over(without_library));
    OA_CHECK(asked.card == std::optional<std::size_t>{1});
    const std::vector<std::string> nvidia_mesa{
        "DRI_PRIME=10de:2520", "MESA_VK_DEVICE_SELECT=10de:2520"
    };
    OA_CHECK(assignments(asked) == nvidia_mesa);
    OA_CHECK(without_library.loads_asked == 1);
    // The least power is Mesa's default card, whatever else is installed.
    asked = linux_gpu_environment(least_power, hybrid, hooks_over(with_library));
    OA_CHECK(asked.card == std::optional<std::size_t>{0});
    OA_CHECK(assignments(asked) == std::vector<std::string>{"DRI_PRIME=0"});

    // Two Radeons: the separate one by its identifiers, the built-in one for
    // the least power.
    const GraphicsCardList two_radeons = card_list(std::vector{radeon_integrated, radeon_discrete});
    FakeEnvironment bare;
    asked = linux_gpu_environment(fastest, two_radeons, hooks_over(bare));
    OA_CHECK(asked.card == std::optional<std::size_t>{1});
    const std::vector<std::string> radeon_mesa{
        "DRI_PRIME=1002:73df", "MESA_VK_DEVICE_SELECT=1002:73df"
    };
    OA_CHECK(assignments(asked) == radeon_mesa);
    asked = linux_gpu_environment(least_power, two_radeons, hooks_over(bare));
    OA_CHECK(asked.card == std::optional<std::size_t>{0});
    OA_CHECK(assignments(asked) == std::vector<std::string>{"DRI_PRIME=0"});
    // Nothing but NVIDIA's own vendor asks about its library.
    OA_CHECK(bare.loads_asked == 0);

    // Intel built in and a Radeon: the Radeon, wherever the list puts it.
    const GraphicsCardList intel_radeon = card_list(std::vector{radeon_discrete, intel_integrated});
    asked = linux_gpu_environment(fastest, intel_radeon, hooks_over(bare));
    OA_CHECK(asked.card == std::optional<std::size_t>{0});
    OA_CHECK(assignments(asked) == radeon_mesa);
    asked = linux_gpu_environment(least_power, intel_radeon, hooks_over(bare));
    OA_CHECK(asked.card == std::optional<std::size_t>{1});

    // Identifiers are written in lower case, four digits each.
    const GraphicsCardList small_ids = card_list(
        std::vector{intel_integrated, ListedCard{"Card", 0x1002, 0x0068, false, CardKind::discrete}}
    );
    asked = linux_gpu_environment(fastest, small_ids, hooks_over(bare));
    OA_CHECK(asked.to_set.size() == 2 && asked.to_set[0].value == "1002:0068");
    const GraphicsCardList no_ids = card_list(
        std::vector{intel_integrated, ListedCard{"Card", 0, 0, false, CardKind::discrete}}
    );
    asked = linux_gpu_environment(fastest, no_ids, hooks_over(bare));
    OA_CHECK(asked.card == std::optional<std::size_t>{1} && asked.to_set.empty());

    // The system's own choice asks for nothing.
    asked = linux_gpu_environment(std::nullopt, hybrid, hooks_over(with_library));
    OA_CHECK(!asked.card && asked.to_set.empty() && asked.kept.empty());

    // No choice to make: one card, software rasterisers only, a list that
    // was not read, a virtual machine's adapter beside one card, and two
    // built-in cards with no separate one for the fastest.
    const std::vector<GraphicsCardList> unchoosable{
        card_list(std::vector{nvidia_discrete}),
        card_list(std::vector{ListedCard{"llvmpipe (LLVM 15.0.7, 256 bits)", 0x10005, 0, false}}),
        card_list({}),
        GraphicsCardList{},
        card_list(
            std::vector{
                radeon_discrete,
                ListedCard{"VMware SVGA 3D", 0x15ad, 0x0405, false, CardKind::virtual_gpu}
            }
        ),
    };
    for (const GraphicsCardList& cards : unchoosable)
        for (const std::optional<bool> low_power : {fastest, least_power}) {
            asked = linux_gpu_environment(low_power, cards, hooks_over(bare));
            OA_CHECK(!asked.card && asked.to_set.empty() && asked.kept.empty());
        }
    const GraphicsCardList both_built_in =
        card_list(std::vector{radeon_integrated, intel_integrated});
    asked = linux_gpu_environment(fastest, both_built_in, hooks_over(bare));
    OA_CHECK(!asked.card && asked.to_set.empty());
    OA_CHECK(card_asked_for(fastest, both_built_in) == std::nullopt);
    OA_CHECK(card_asked_for(std::nullopt, hybrid) == std::nullopt);
    OA_CHECK(card_asked_for(fastest, hybrid) == std::optional<std::size_t>{1});

    // A variable the process has stays: the others are still set.
    FakeEnvironment partly;
    partly.variables.insert("DRI_PRIME");
    asked = linux_gpu_environment(fastest, two_radeons, hooks_over(partly));
    OA_CHECK(assignments(asked) == std::vector<std::string>{"MESA_VK_DEVICE_SELECT=1002:73df"});
    OA_CHECK(asked.kept == std::vector<std::string>{"DRI_PRIME"});
    FakeEnvironment all_set;
    all_set.variables.insert({"DRI_PRIME", "MESA_VK_DEVICE_SELECT"});
    asked = linux_gpu_environment(fastest, two_radeons, hooks_over(all_set));
    OA_CHECK(asked.to_set.empty() && asked.kept.size() == 2);
    FakeEnvironment offload_set;
    offload_set.loadable.insert(std::string(nvidia_glx_library));
    offload_set.variables.insert("__GLX_VENDOR_LIBRARY_NAME");
    asked = linux_gpu_environment(fastest, hybrid, hooks_over(offload_set));
    OA_CHECK(asked.to_set.size() == 2 && asked.kept.size() == 1);
    // Even for the least power: the player's own DRI_PRIME decides.
    FakeEnvironment player_chose;
    player_chose.variables.insert("DRI_PRIME");
    asked = linux_gpu_environment(least_power, hybrid, hooks_over(player_chose));
    OA_CHECK(asked.to_set.empty() && asked.kept == std::vector<std::string>{"DRI_PRIME"});

    // Hooks left null: no variable is set, and no library loads.
    asked = linux_gpu_environment(fastest, hybrid, EnvironmentHooks{});
    OA_CHECK(assignments(asked) == nvidia_mesa);
    apply_gpu_environment(asked, EnvironmentHooks{});

    // The apply layer sets what was asked, in order, through the hook.
    FakeEnvironment applied;
    applied.loadable.insert(std::string(nvidia_glx_library));
    const EnvironmentHooks applying = hooks_over(applied);
    apply_gpu_environment(linux_gpu_environment(fastest, hybrid, applying), applying);
    OA_CHECK(applied.set_calls.size() == 3);
    OA_CHECK(applied.set_calls[0].first == "__NV_PRIME_RENDER_OFFLOAD");
    OA_CHECK(applied.set_calls[0].second == "1");
    OA_CHECK(applied.set_calls[2].first == "__VK_LAYER_NV_optimus");
    // A second start in the same environment finds them all set.
    const GpuEnvironment again = linux_gpu_environment(fastest, hybrid, applying);
    OA_CHECK(again.to_set.empty() && again.kept.size() == 3);
}

/// The card an adapter's name is: each interface words a card's name its
/// own way, so the card whose name shares most words with it is chosen; a
/// name that shares none, and a draw, name no card.
void test_card_of_adapter() {
    const GraphicsCardList radeons = card_list(std::vector{radeon_integrated, radeon_discrete});
    // OpenGL's names, from Mesa.
    OA_CHECK(
        card_of_adapter(radeons, "AMD Radeon Graphics (renoir, LLVM 15.0.7, DRM 3.49, 6.1.0)") ==
        std::optional<std::size_t>{0}
    );
    OA_CHECK(
        card_of_adapter(
            radeons, "AMD Radeon RX 6700M (radeonsi, navi22, LLVM 15.0.7, DRM 3.49, 6.1.0)"
        ) == std::optional<std::size_t>{1}
    );
    // Vulkan's own names for the cards.
    OA_CHECK(
        card_of_adapter(radeons, "AMD Radeon Graphics (RADV RENOIR)") ==
        std::optional<std::size_t>{0}
    );
    OA_CHECK(
        card_of_adapter(radeons, "amd radeon rx 6700m (radv navi22)") ==
        std::optional<std::size_t>{1}
    );
    const GraphicsCardList hybrid = card_list(std::vector{intel_integrated, nvidia_discrete});
    OA_CHECK(
        card_of_adapter(hybrid, "NVIDIA GeForce RTX 3060 Laptop GPU/PCIe/SSE2") ==
        std::optional<std::size_t>{1}
    );
    OA_CHECK(
        card_of_adapter(hybrid, "Mesa Intel(R) Xe Graphics (TGL GT2)") ==
        std::optional<std::size_t>{0}
    );
    // Nothing in common, and a name that fits two cards alike.
    OA_CHECK(!card_of_adapter(hybrid, "llvmpipe (LLVM 15.0.7, 256 bits)"));
    OA_CHECK(!card_of_adapter(hybrid, ""));
    OA_CHECK(!card_of_adapter(card_list({}), "AMD Radeon Graphics"));
    OA_CHECK(!card_of_adapter(radeons, "AMD Radeon"));
    // The single letters of a trademarked name are no words.
    OA_CHECK(!card_of_adapter(hybrid, "R"));
}

/// The machine's own list, which every Apple system answers with at least
/// one device; and a graphics device made with each preference for a card,
/// each made where SDL's own choice is.
void test_machine_cards() {
    const GraphicsCardList cards = list_graphics_cards();
    std::printf("graphics cards listed: %s\n", cards.listed ? "yes" : "no");
    for (const std::string& name : cards.names)
        std::printf("  %s\n", name.c_str());
#if defined(__APPLE__)
    OA_CHECK(cards.listed && !cards.names.empty());
#endif
    OA_CHECK(!device_power_preference().has_value());
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    constexpr uint32_t formats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL;
    bool default_made = false;
    for (const std::optional<bool> low_power :
         {std::optional<bool>{}, std::optional<bool>{true}, std::optional<bool>{false}}) {
        set_device_power_preference(low_power);
        OA_CHECK(device_power_preference() == low_power);
        SDL_GPUDevice* device = create_gpu_device(formats);
        const std::string adapter = gpu_device_adapter(device);
        std::printf(
            "graphics device asking for %s: %s\n",
            !low_power ? "SDL's choice" : (*low_power ? "least power" : "the fastest"),
            device != nullptr ? adapter.c_str() : SDL_GetError()
        );
        if (!low_power)
            default_made = device != nullptr;
        else
            OA_CHECK(!default_made || device != nullptr);
        if (device != nullptr)
            SDL_DestroyGPUDevice(device);
    }
    set_device_power_preference(std::nullopt);
    SDL_Quit();
}

#if defined(_WIN32)
/// The libraries of the graphics interfaces the readers reach, which no
/// Windows build links: Direct3D 9, 11 and 12, DXGI, OpenGL, OpenGL ES 2
/// through EGL, and Vulkan.
constexpr std::array<std::string_view, 8> kGraphicsLibraries = {
    "d3d9.dll",
    "d3d11.dll",
    "d3d12.dll",
    "dxgi.dll",
    "opengl32.dll",
    "libegl.dll",
    "libglesv2.dll",
    "vulkan-1.dll",
};

/// Returns a library name in lower case.
///
/// @param name the name, as the import table spells it
/// @return the name with A to Z lowered
std::string lowered(std::string_view name) {
    std::string result(name);
    std::transform(result.begin(), result.end(), result.begin(), [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    });
    return result;
}

/// Lists the libraries a loaded image imports, its delay-loaded ones too.
///
/// @param image the image, as the system loaded it
/// @return the libraries' names, in lower case
std::vector<std::string> imported_libraries(HMODULE image) {
    const auto* base = reinterpret_cast<const unsigned char*>(image);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const auto& directories = headers->OptionalHeader.DataDirectory;
    std::vector<std::string> names;
    const auto& imports = directories[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (imports.VirtualAddress != 0)
        for (auto* entry =
                 reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress);
             entry->Name != 0;
             ++entry)
            names.push_back(lowered(reinterpret_cast<const char*>(base + entry->Name)));
    const auto& delayed = directories[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
    if (delayed.VirtualAddress != 0)
        for (auto* entry =
                 reinterpret_cast<const IMAGE_DELAYLOAD_DESCRIPTOR*>(base + delayed.VirtualAddress);
             entry->DllNameRVA != 0;
             ++entry)
            names.push_back(lowered(reinterpret_cast<const char*>(base + entry->DllNameRVA)));
    return names;
}

/// The test's own executable, which links the probe and SDL, imports no
/// graphics library, so one Windows package starts where any is missing.
void test_no_graphics_library_imported() {
    const std::vector<std::string> names = imported_libraries(GetModuleHandleW(nullptr));
    // The executable imports at least the system's own kernel library, so
    // the table was found.
    OA_CHECK(std::find(names.begin(), names.end(), "kernel32.dll") != names.end());
    for (const std::string_view library : kGraphicsLibraries) {
        const bool imported = std::find(names.begin(), names.end(), library) != names.end();
        if (imported)
            std::fprintf(
                stderr, "imports %.*s\n", static_cast<int>(library.size()), library.data()
            );
        OA_CHECK(!imported);
    }
}
#endif

} // namespace

/// A Direct3D 9 device's answers read as its states, and every renderer
/// this test can make, which has no such device, answers unknown.
void test_device_state() {
    OA_CHECK(device_state_from_result(0) == DeviceState::ok);
    OA_CHECK(device_state_from_result(device_lost_result) == DeviceState::lost);
    OA_CHECK(device_state_from_result(device_not_reset_result) == DeviceState::not_reset);
    // Another failure, and another success code, are neither.
    OA_CHECK(device_state_from_result(kOtherDeviceFailure) == DeviceState::unknown);
    OA_CHECK(device_state_from_result(kOtherSuccess) == DeviceState::unknown);
    OA_CHECK(device_state(nullptr) == DeviceState::unknown);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        OA_CHECK(false);
        return;
    }
    constexpr int kWindowWidth = 64;
    constexpr int kWindowHeight = 48;
    SDL_Window* window = SDL_CreateWindow("render probe test", kWindowWidth, kWindowHeight, 0);
    OA_CHECK(window != nullptr);
    SDL_Renderer* renderer =
        window != nullptr ? SDL_CreateRenderer(window, software_renderer.data()) : nullptr;
    OA_CHECK(renderer != nullptr);
    if (renderer != nullptr) {
        OA_CHECK(device_state(renderer) == DeviceState::unknown);
        SDL_DestroyRenderer(renderer);
    }
    if (window != nullptr)
        SDL_DestroyWindow(window);
    SDL_Quit();
}

int main() {
    test_rasteriser_names();
    test_device_state();
    test_fixed_texture_limit();
    test_adapter_needed();
    test_run_class();
    test_capable_before_vista();
    test_loses_device_in_ordinary_use();
    test_vertical_sync_resets_device();
    test_describe_reported();
    test_classify();
    test_clean_name();
    test_native_window_framebuffer();
    test_software_renderer();
    test_gpu_device_adapter();
    test_sum_device_local_heaps();
    test_no_video_memory();
    test_gpu_device_video_memory();
    test_metal_renderer_video_memory();
    test_card_list();
    test_gpu_environment();
    test_card_of_adapter();
    test_machine_cards();
#if defined(_WIN32)
    test_no_graphics_library_imported();
#endif
    return oa::test::check_exit_status();
}
