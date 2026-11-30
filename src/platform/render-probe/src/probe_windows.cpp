// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Direct3D renderers' adapter on Windows, and whether the game runs
// under Wine. One Windows package runs on every Windows release from XP, so
// nothing here depends on the Windows version and nothing links a graphics
// library: the adapter is read through the device and swap chain SDL made
// for its renderer, by calls on those objects alone, with the interface
// identifiers defined here; Wine is found by looking up a function of
// ntdll.dll, which every process has loaded. The local video memory of a
// DXGI adapter is read in the same way, through the adapter of SDL's device,
// or through a DXGI factory made by the CreateDXGIFactory1 of the dxgi.dll
// the process has already loaded.
#include "readers.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// Declares the methods that return a structure as taking a pointer to it,
// which is how the Direct3D 12 interfaces return one, with every compiler
// (ID3D12Device::GetAdapterLuid).
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#include <windows.h>

#include <d3d9.h>
#include <dxgi.h>
#if __has_include(<d3d12.h>) && __has_include(<dxgi1_4.h>)
#define OA_RENDER_PROBE_DIRECT3D12 1
#include <d3d12.h>
#include <dxgi1_4.h>
#endif

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>

namespace oa::platform::render_probe::readers {
namespace {

/// The IDXGIDevice interface's identifier.
constexpr GUID kDxgiDeviceInterface{
    0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}
};
/// The IDXGIAdapter1 interface's identifier.
constexpr GUID kDxgiAdapter1Interface{
    0x29038f61, 0x3839, 0x4626, {0x91, 0xfd, 0x08, 0x68, 0x79, 0x01, 0x1a, 0x05}
};
/// The IDXGIFactory1 interface's identifier.
constexpr GUID kDxgiFactory1Interface{
    0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}
};
#if defined(OA_RENDER_PROBE_DIRECT3D12)
/// The IDXGIFactory4 interface's identifier.
constexpr GUID kDxgiFactory4Interface{
    0x1bc6ea02, 0xef36, 0x464f, {0xbf, 0x0c, 0x21, 0xca, 0x39, 0xe5, 0x16, 0x8a}
};
/// The IDXGIFactory1 interface's identifier.
constexpr GUID kDxgiFactory1Interface{
    0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}
};
/// The IDXGIAdapter3 interface's identifier.
constexpr GUID kDxgiAdapter3Interface{
    0x645967a4, 0x1392, 0x4310, {0xa7, 0x98, 0x80, 0x53, 0xce, 0x3e, 0x93, 0xfd}
};
#endif

/// SDL's name for its Direct3D 9 renderer.
constexpr std::string_view kDirect3d9Renderer = "direct3d";
/// SDL's name for its Direct3D 11 renderer.
constexpr std::string_view kDirect3d11Renderer = "direct3d11";
/// GetAdapterIdentifier's flags for the cheap form, which leaves out the
/// driver's certification.
constexpr DWORD kPlainAdapterIdentifier = 0;

/// Holds one reference to a COM object and releases it when it goes.
template <typename Interface>
class Reference {
  public:

    Reference() = default;
    Reference(const Reference&) = delete;
    Reference& operator=(const Reference&) = delete;

    /// Releases the reference held, if any.
    ~Reference() {
        if (object_ != nullptr)
            object_->Release();
    }

    /// Returns the object.
    ///
    /// @return the object; null for none
    [[nodiscard]] Interface* get() const noexcept { return object_; }

    /// Returns the object, for a call on it.
    ///
    /// @return the object
    Interface* operator->() const noexcept { return object_; }

    /// Returns where a call that hands out a reference writes it.
    ///
    /// @return the held pointer's address; it holds none yet
    [[nodiscard]] Interface** out() noexcept { return &object_; }

    /// Returns where QueryInterface and its kind write the reference.
    ///
    /// @return the held pointer's address, untyped; it holds none yet
    [[nodiscard]] void** out_untyped() noexcept { return reinterpret_cast<void**>(&object_); }

  private:

    Interface* object_{};
};

/// Converts UTF-16 text to UTF-8.
///
/// @param text the text, up to its first zero or its end
/// @param units the units the text may hold
/// @return the text in UTF-8; empty when it cannot be converted
std::string utf8_from_wide(const wchar_t* text, std::size_t units) {
    const int length = static_cast<int>(std::find(text, text + units, L'\0') - text);
    if (length == 0)
        return {};
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0)
        return {};
    std::string converted(static_cast<std::size_t>(bytes), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, text, length, converted.data(), bytes, nullptr, nullptr) !=
        bytes)
        return {};
    return converted;
}

/// Converts text in the system's code page to UTF-8.
///
/// @param text the text, up to its first zero or its end
/// @param bytes the bytes the text may hold
/// @return the text in UTF-8; empty when it cannot be converted
std::string utf8_from_system(const char* text, std::size_t bytes) {
    const int length = static_cast<int>(std::find(text, text + bytes, '\0') - text);
    if (length == 0)
        return {};
    const int units = MultiByteToWideChar(CP_ACP, 0, text, length, nullptr, 0);
    if (units <= 0)
        return {};
    std::wstring wide(static_cast<std::size_t>(units), L'\0');
    if (MultiByteToWideChar(CP_ACP, 0, text, length, wide.data(), units) != units)
        return {};
    return utf8_from_wide(wide.data(), wide.size());
}

/// Reads a DXGI adapter's description: its name, identifiers and, where
/// the adapter gives the newer description, its software flag.
///
/// @param adapter the adapter
/// @param[in,out] facts the facts the description fills
/// @return true when the description was read
bool read_dxgi_adapter(IDXGIAdapter* adapter, AdapterFacts& facts) {
    Reference<IDXGIAdapter1> newer;
    if (SUCCEEDED(adapter->QueryInterface(kDxgiAdapter1Interface, newer.out_untyped())) &&
        newer.get() != nullptr) {
        DXGI_ADAPTER_DESC1 description{};
        if (FAILED(newer->GetDesc1(&description)))
            return false;
        facts.adapter = utf8_from_wide(description.Description, std::size(description.Description));
        facts.vendor_id = description.VendorId;
        facts.device_id = description.DeviceId;
        facts.software_flag = (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
        return true;
    }
    DXGI_ADAPTER_DESC description{};
    if (FAILED(adapter->GetDesc(&description)))
        return false;
    facts.adapter = utf8_from_wide(description.Description, std::size(description.Description));
    facts.vendor_id = description.VendorId;
    facts.device_id = description.DeviceId;
    return true;
}

/// Reads the adapter of SDL's Direct3D 9 device: the identifier of the
/// adapter the device was created on, in its cheap form.
///
/// @param properties the renderer's properties
/// @param[in,out] facts the facts the identifier fills
/// @return true when it was read
bool read_direct3d9(SDL_PropertiesID properties, AdapterFacts& facts) {
    auto* device = static_cast<IDirect3DDevice9*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D9_DEVICE_POINTER, nullptr)
    );
    if (device == nullptr)
        return false;
    D3DDEVICE_CREATION_PARAMETERS creation{};
    if (FAILED(device->GetCreationParameters(&creation)))
        return false;
    Reference<IDirect3D9> direct3d;
    if (FAILED(device->GetDirect3D(direct3d.out())) || direct3d.get() == nullptr)
        return false;
    D3DADAPTER_IDENTIFIER9 identifier{};
    if (FAILED(direct3d->GetAdapterIdentifier(
            creation.AdapterOrdinal, kPlainAdapterIdentifier, &identifier
        )))
        return false;
    facts.adapter = utf8_from_system(identifier.Description, std::size(identifier.Description));
    facts.vendor_id = identifier.VendorId;
    facts.device_id = identifier.DeviceId;
    return true;
}

/// Reads the DXGI adapter of SDL's Direct3D 11 device.
///
/// @param properties the renderer's properties
/// @param[in,out] facts the facts the adapter's description fills
/// @return true when it was read
bool read_direct3d11(SDL_PropertiesID properties, AdapterFacts& facts) {
    auto* device = static_cast<IUnknown*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, nullptr)
    );
    if (device == nullptr)
        return false;
    Reference<IDXGIDevice> dxgi_device;
    if (FAILED(device->QueryInterface(kDxgiDeviceInterface, dxgi_device.out_untyped())) ||
        dxgi_device.get() == nullptr)
        return false;
    Reference<IDXGIAdapter> adapter;
    if (FAILED(dxgi_device->GetAdapter(adapter.out())) || adapter.get() == nullptr)
        return false;
    return read_dxgi_adapter(adapter.get(), facts);
}

/// Reads the DXGI adapter of SDL's Direct3D 12 device: the swap chain's
/// factory finds the adapter by the device's locally unique identifier.
/// Built only where the toolchain has the Direct3D 12 headers; elsewhere the
/// adapter reads as unknown.
///
/// @param properties the renderer's properties
/// @param[in,out] facts the facts the adapter's description fills
/// @return true when it was read
bool read_direct3d12(
    [[maybe_unused]] SDL_PropertiesID properties, [[maybe_unused]] AdapterFacts& facts
) {
#if defined(OA_RENDER_PROBE_DIRECT3D12)
    auto* device = static_cast<ID3D12Device*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D12_DEVICE_POINTER, nullptr)
    );
    auto* swap_chain = static_cast<IDXGISwapChain*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D12_SWAPCHAIN_POINTER, nullptr)
    );
    if (device == nullptr || swap_chain == nullptr)
        return false;
    const LUID adapter_id = device->GetAdapterLuid();
    Reference<IDXGIFactory4> factory;
    if (FAILED(swap_chain->GetParent(kDxgiFactory4Interface, factory.out_untyped())) ||
        factory.get() == nullptr)
        return false;
    Reference<IDXGIAdapter1> adapter;
    if (FAILED(
            factory->EnumAdapterByLuid(adapter_id, kDxgiAdapter1Interface, adapter.out_untyped())
        ) ||
        adapter.get() == nullptr)
        return false;
    return read_dxgi_adapter(adapter.get(), facts);
#else
    return false;
#endif
}

#if defined(OA_RENDER_PROBE_DIRECT3D12)
/// Reads a DXGI adapter's local video memory (IDXGIAdapter3, from Windows
/// 10): this process's usage and its budget.
///
/// @param adapter the adapter
/// @return the figures; read is false where the adapter does not give them
VideoMemory dxgi_adapter_memory(IUnknown* adapter) {
    Reference<IDXGIAdapter3> newer;
    if (FAILED(adapter->QueryInterface(kDxgiAdapter3Interface, newer.out_untyped())) ||
        newer.get() == nullptr)
        return {};
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if (FAILED(newer->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)))
        return {};
    VideoMemory memory{};
    memory.read = true;
    memory.used = info.CurrentUsage;
    memory.available = info.Budget;
    return memory;
}

/// Reads the local video memory of the DXGI adapter of SDL's Direct3D 11
/// device.
///
/// @param properties the renderer's properties
/// @return the figures; read is false where none were given
VideoMemory direct3d11_memory(SDL_PropertiesID properties) {
    auto* device = static_cast<IUnknown*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, nullptr)
    );
    if (device == nullptr)
        return {};
    Reference<IDXGIDevice> dxgi_device;
    if (FAILED(device->QueryInterface(kDxgiDeviceInterface, dxgi_device.out_untyped())) ||
        dxgi_device.get() == nullptr)
        return {};
    Reference<IDXGIAdapter> adapter;
    if (FAILED(dxgi_device->GetAdapter(adapter.out())) || adapter.get() == nullptr)
        return {};
    return dxgi_adapter_memory(adapter.get());
}

/// Reads the local video memory of the DXGI adapter of SDL's Direct3D 12
/// device, found by the device's locally unique identifier through the swap
/// chain's factory.
///
/// @param properties the renderer's properties
/// @return the figures; read is false where none were given
VideoMemory direct3d12_memory(SDL_PropertiesID properties) {
    auto* device = static_cast<ID3D12Device*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D12_DEVICE_POINTER, nullptr)
    );
    auto* swap_chain = static_cast<IDXGISwapChain*>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_D3D12_SWAPCHAIN_POINTER, nullptr)
    );
    if (device == nullptr || swap_chain == nullptr)
        return {};
    const LUID adapter_id = device->GetAdapterLuid();
    Reference<IDXGIFactory4> factory;
    if (FAILED(swap_chain->GetParent(kDxgiFactory4Interface, factory.out_untyped())) ||
        factory.get() == nullptr)
        return {};
    Reference<IDXGIAdapter1> adapter;
    if (FAILED(
            factory->EnumAdapterByLuid(adapter_id, kDxgiAdapter1Interface, adapter.out_untyped())
        ) ||
        adapter.get() == nullptr)
        return {};
    return dxgi_adapter_memory(adapter.get());
}

/// The shape of CreateDXGIFactory1.
using CreateFactory1 = HRESULT(WINAPI*)(const GUID&, void**);

/// Makes a DXGI factory through the CreateDXGIFactory1 of the dxgi.dll the
/// process has loaded; none where it has not loaded it.
///
/// @param[out] factory where the factory goes
/// @return true when it was made
bool make_dxgi_factory(Reference<IDXGIFactory1>& factory) {
    const HMODULE dxgi = GetModuleHandleW(L"dxgi.dll");
    if (dxgi == nullptr)
        return false;
    // A direct cast of GetProcAddress is a cast between function types,
    // which this build rejects; the pointer is copied instead.
    const auto looked_up = GetProcAddress(dxgi, "CreateDXGIFactory1");
    CreateFactory1 create = nullptr;
    static_assert(sizeof(create) == sizeof(looked_up));
    std::memcpy(&create, &looked_up, sizeof(create));
    return create != nullptr && SUCCEEDED(create(kDxgiFactory1Interface, factory.out_untyped())) &&
           factory.get() != nullptr;
}

/// Reads a hardware adapter's description: its name, cleaned.
///
/// @param adapter the adapter
/// @param[out] name its name
/// @return false for an adapter that draws on the processor, or one whose
///     description could not be read
bool hardware_adapter_name(IDXGIAdapter1* adapter, std::string& name) {
    DXGI_ADAPTER_DESC1 description{};
    if (FAILED(adapter->GetDesc1(&description)) ||
        (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
        return false;
    name = clean_name(utf8_from_wide(description.Description, std::size(description.Description)));
    return true;
}
#endif
} // namespace

bool read_direct3d_adapter(SDL_Renderer* renderer, AdapterFacts& facts) {
    const SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
    if (facts.renderer == kDirect3d9Renderer)
        return read_direct3d9(properties, facts);
    if (facts.renderer == kDirect3d11Renderer)
        return read_direct3d11(properties, facts);
    return read_direct3d12(properties, facts);
}

DeviceState direct3d9_device_state(SDL_Renderer* renderer) noexcept {
    auto* device = static_cast<IDirect3DDevice9*>(SDL_GetPointerProperty(
        SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_D3D9_DEVICE_POINTER, nullptr
    ));
    if (device == nullptr)
        return DeviceState::unknown;
    return device_state_from_result(static_cast<int32_t>(device->TestCooperativeLevel()));
}

VideoMemory read_direct3d_memory(
    [[maybe_unused]] SDL_Renderer* renderer, [[maybe_unused]] std::string_view name
) {
#if defined(OA_RENDER_PROBE_DIRECT3D12)
    const SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
    if (name == kDirect3d11Renderer)
        return direct3d11_memory(properties);
    if (name != kDirect3d9Renderer)
        return direct3d12_memory(properties);
#endif
    return {};
}

VideoMemory read_dxgi_memory_by_name([[maybe_unused]] std::string_view adapter) {
#if defined(OA_RENDER_PROBE_DIRECT3D12)
    Reference<IDXGIFactory1> factory;
    if (!make_dxgi_factory(factory))
        return {};
    // The adapter of the name, or the only hardware adapter there is.
    constexpr UINT kNone = ~UINT{0};
    UINT only = kNone;
    UINT hardware = 0;
    for (UINT index = 0;; ++index) {
        Reference<IDXGIAdapter1> candidate;
        if (FAILED(factory->EnumAdapters1(index, candidate.out())) || candidate.get() == nullptr)
            break;
        std::string name;
        if (!hardware_adapter_name(candidate.get(), name))
            continue;
        if (!adapter.empty() && name == adapter)
            return dxgi_adapter_memory(candidate.get());
        only = index;
        ++hardware;
    }
    if (hardware != 1)
        return {};
    Reference<IDXGIAdapter1> chosen;
    if (FAILED(factory->EnumAdapters1(only, chosen.out())) || chosen.get() == nullptr)
        return {};
    return dxgi_adapter_memory(chosen.get());
#else
    return {};
#endif
}

bool list_dxgi_cards(std::vector<ListedCard>& listed) {
    // dxgi.dll comes with Vista; a Windows before it lists nothing. The
    // library stays loaded, as SDL's own Direct3D renderers keep it.
    const HMODULE library = LoadLibraryW(L"dxgi.dll");
    if (library == nullptr)
        return false;
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    const auto create_factory = reinterpret_cast<CreateFactory>(
        reinterpret_cast<void*>(GetProcAddress(library, "CreateDXGIFactory1"))
    );
    if (create_factory == nullptr)
        return false;
    Reference<IDXGIFactory1> factory;
    if (FAILED(create_factory(kDxgiFactory1Interface, factory.out_untyped())) ||
        factory.get() == nullptr)
        return false;
    for (UINT index = 0;; ++index) {
        Reference<IDXGIAdapter1> adapter;
        if (FAILED(factory->EnumAdapters1(index, adapter.out())) || adapter.get() == nullptr)
            break;
        AdapterFacts facts;
        if (!read_dxgi_adapter(adapter.get(), facts))
            continue;
        listed.push_back({facts.adapter, facts.vendor_id, facts.device_id, facts.software_flag});
    }
    return true;
}

bool running_under_wine() {
    const HMODULE system_library = GetModuleHandleW(L"ntdll.dll");
    return system_library != nullptr &&
           GetProcAddress(system_library, "wine_get_version") != nullptr;
}

} // namespace oa::platform::render_probe::readers
