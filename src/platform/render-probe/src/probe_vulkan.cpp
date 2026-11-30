// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Vulkan renderer's adapter, on Windows and Linux: the physical device
// SDL chose, read through the vkGetInstanceProcAddr of the Vulkan library
// SDL loaded and the instance SDL made. No Vulkan header is used: the head
// of the device's properties is declared here, in a buffer larger than the
// whole structure, which the device fills. Then the memory budget of a
// physical device (VK_EXT_memory_budget), read through a Vulkan 1.1 instance
// of the probe's own, made once through the same library and kept, with the
// structures it needs declared here as Vulkan lays them out.
// SDL loaded and the instance SDL made; and the machine's physical devices,
// listed through an instance made for that alone. No Vulkan header is used:
// the head of the device's properties is declared here, in a buffer larger
// than the whole structure, which the device fills, and the two structures
// an instance is made from.
#include "readers.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace oa::platform::render_probe::readers {
namespace {

#if defined(_WIN32)
#define OA_VULKAN_CALL __stdcall
#else
#define OA_VULKAN_CALL
#endif

/// Bytes of a Vulkan device name, its terminating zero included.
constexpr std::size_t kDeviceNameBytes = 256;
/// Bytes of a Vulkan pipeline cache identifier.
constexpr std::size_t kPipelineCacheIdBytes = 16;
/// Bytes kept for the device's properties: more than the whole structure
/// takes on any system (824 bytes on a 64-bit one).
constexpr std::size_t kDevicePropertiesBytes = 1024;
/// The device type of a device that draws on the processor.
constexpr int32_t kCpuDeviceType = 4;

/// The head of the device limits: the two image limits read, and a 64-bit
/// field that gives the head the alignment the whole limits structure has
/// on this system, whose own 64-bit fields follow.
struct LimitsHead {
    uint32_t max_image_dimension_1d{}; ///< the largest 1D image, texels
    uint32_t max_image_dimension_2d{}; ///< the largest side of a 2D image, texels
    uint64_t alignment_of_the_rest{};  ///< not read: sets the alignment
};

/// The head of a Vulkan physical device's properties, up to its limits,
/// laid out as the whole structure lays it out.
struct DevicePropertiesHead {
    uint32_t api_version{};    ///< the Vulkan version the device supports
    uint32_t driver_version{}; ///< the driver's own version number
    uint32_t vendor_id{};      ///< the PCI vendor identifier, or the Khronos one for others
    uint32_t device_id{};      ///< the device identifier
    int32_t device_type{};     ///< kCpuDeviceType for a device that draws on the processor
    char device_name[kDeviceNameBytes]{};               ///< zero-terminated UTF-8
    uint8_t pipeline_cache_id[kPipelineCacheIdBytes]{}; ///< not read
    LimitsHead limits{};                                ///< the head of the device limits
};

static_assert(offsetof(DevicePropertiesHead, device_name) == 20);
static_assert(offsetof(DevicePropertiesHead, pipeline_cache_id) == 276);
static_assert(sizeof(DevicePropertiesHead) <= kDevicePropertiesBytes);

/// VK_STRUCTURE_TYPE_APPLICATION_INFO and VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO.
constexpr int32_t kApplicationInfoType = 0;
constexpr int32_t kInstanceCreateInfoType = 1;
/// Vulkan 1.0, the version the listing instance asks for.
constexpr uint32_t kVulkan10 = uint32_t{1} << 22;
/// VK_SUCCESS and VK_INCOMPLETE, which still fills what it returns.
constexpr int32_t kSuccess = 0;
constexpr int32_t kIncomplete = 5;
/// The most physical devices listed.
constexpr uint32_t kMostDevices = 16;

/// VkApplicationInfo, field for field.
struct ApplicationInfo {
    int32_t type{kApplicationInfoType};
    const void* next{};
    const char* application_name{};
    uint32_t application_version{};
    const char* engine_name{};
    uint32_t engine_version{};
    uint32_t api_version{kVulkan10};
};

/// VkInstanceCreateInfo, field for field.
struct InstanceCreateInfo {
    int32_t type{kInstanceCreateInfoType};
    const void* next{};
    uint32_t flags{};
    const ApplicationInfo* application{};
    uint32_t layer_count{};
    const char* const* layers{};
    uint32_t extension_count{};
    const char* const* extensions{};
};

/// The shape of vkGetInstanceProcAddr.
using GetInstanceProcAddress = SDL_FunctionPointer(OA_VULKAN_CALL*)(VkInstance, const char*);
/// The shape of vkGetPhysicalDeviceProperties, which writes the whole
/// properties structure.
using GetDeviceProperties = void(OA_VULKAN_CALL*)(VkPhysicalDevice, void*);
/// The shapes of vkCreateInstance, vkDestroyInstance and
/// vkEnumeratePhysicalDevices.
using CreateInstance =
    int32_t(OA_VULKAN_CALL*)(const InstanceCreateInfo*, const void*, VkInstance*);
using DestroyInstance = void(OA_VULKAN_CALL*)(VkInstance, const void*);
using EnumerateDevices = int32_t(OA_VULKAN_CALL*)(VkInstance, uint32_t*, VkPhysicalDevice*);

/// Reads a physical device's properties.
///
/// @param get_properties vkGetPhysicalDeviceProperties
/// @param device the device
/// @return the head of its properties
DevicePropertiesHead
device_properties(GetDeviceProperties get_properties, VkPhysicalDevice device) {
    alignas(DevicePropertiesHead) std::array<uint8_t, kDevicePropertiesBytes> whole{};
    get_properties(device, whole.data());
    DevicePropertiesHead head{};
    std::memcpy(&head, whole.data(), sizeof head);
    return head;
}

/// Lists the physical devices of an instance made for it.
///
/// @param get_address the Vulkan library's vkGetInstanceProcAddr
/// @param[out] listed the devices
/// @return false where no instance could be made
bool list_with(GetInstanceProcAddress get_address, std::vector<ListedCard>& listed) {
    const auto create_instance =
        reinterpret_cast<CreateInstance>(get_address(nullptr, "vkCreateInstance"));
    if (create_instance == nullptr)
        return false;
    const ApplicationInfo application{.application_name = "Open Annihilation"};
    const InstanceCreateInfo creation{.application = &application};
    VkInstance instance = nullptr;
    if (create_instance(&creation, nullptr, &instance) != kSuccess || instance == nullptr)
        return false;
    const auto destroy_instance =
        reinterpret_cast<DestroyInstance>(get_address(instance, "vkDestroyInstance"));
    const auto enumerate =
        reinterpret_cast<EnumerateDevices>(get_address(instance, "vkEnumeratePhysicalDevices"));
    const auto get_properties = reinterpret_cast<GetDeviceProperties>(
        get_address(instance, "vkGetPhysicalDeviceProperties")
    );
    bool answered = false;
    if (enumerate != nullptr && get_properties != nullptr) {
        std::array<VkPhysicalDevice, kMostDevices> devices{};
        uint32_t count = kMostDevices;
        const int32_t result = enumerate(instance, &count, devices.data());
        if (result == kSuccess || result == kIncomplete) {
            answered = true;
            for (uint32_t index = 0; index < std::min(count, kMostDevices); ++index) {
                const DevicePropertiesHead head = device_properties(get_properties, devices[index]);
                const char* name = head.device_name;
                listed.push_back(
                    {std::string(name, std::find(name, name + kDeviceNameBytes, '\0')),
                     head.vendor_id,
                     head.device_id,
                     head.device_type == kCpuDeviceType}
                );
            }
        }
    }
    if (destroy_instance != nullptr)
        destroy_instance(instance, nullptr);
    return answered;
}

/// Vulkan's VK_SUCCESS.
constexpr int32_t kSuccess = 0;
/// Vulkan's VK_INCOMPLETE: an enumeration filled the room it was given.
constexpr int32_t kIncomplete = 5;
/// VK_STRUCTURE_TYPE_APPLICATION_INFO.
constexpr int32_t kApplicationInfoType = 0;
/// VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO.
constexpr int32_t kInstanceCreateInfoType = 1;
/// VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2.
constexpr int32_t kMemoryProperties2Type = 1000059006;
/// VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT.
constexpr int32_t kMemoryBudgetType = 1000237000;
/// The Vulkan version the probe's instance asks for, 1.1, in which
/// vkGetPhysicalDeviceMemoryProperties2 is core (VK_MAKE_API_VERSION(0, 1, 1, 0)).
constexpr uint32_t kApiVersion11 = (1U << 22U) | (1U << 12U);
/// The device extension that gives the memory budget.
constexpr std::string_view kMemoryBudgetExtension = "VK_EXT_memory_budget";
/// VK_MAX_MEMORY_TYPES.
constexpr std::size_t kMaxMemoryTypes = 32;
/// VK_MAX_MEMORY_HEAPS.
constexpr std::size_t kMaxMemoryHeaps = 16;
/// VK_MAX_EXTENSION_NAME_SIZE.
constexpr std::size_t kExtensionNameBytes = 256;

/// VkApplicationInfo.
struct ApplicationInfo {
    int32_t type{kApplicationInfoType}; ///< sType
    const void* next{};                 ///< pNext
    const char* application_name{};     ///< pApplicationName
    uint32_t application_version{};     ///< applicationVersion
    const char* engine_name{};          ///< pEngineName
    uint32_t engine_version{};          ///< engineVersion
    uint32_t api_version{};             ///< apiVersion
};

/// VkInstanceCreateInfo.
struct InstanceCreateInfo {
    int32_t type{kInstanceCreateInfoType}; ///< sType
    const void* next{};                    ///< pNext
    uint32_t flags{};                      ///< flags
    const ApplicationInfo* application{};  ///< pApplicationInfo
    uint32_t layer_count{};                ///< enabledLayerCount
    const char* const* layers{};           ///< ppEnabledLayerNames
    uint32_t extension_count{};            ///< enabledExtensionCount
    const char* const* extensions{};       ///< ppEnabledExtensionNames
};

/// VkExtensionProperties.
struct ExtensionProperties {
    char name[kExtensionNameBytes]{}; ///< extensionName, zero-terminated
    uint32_t spec_version{};          ///< specVersion
};

/// VkMemoryType.
struct MemoryType {
    uint32_t property_flags{}; ///< propertyFlags
    uint32_t heap_index{};     ///< heapIndex
};

/// VkMemoryHeap.
struct MemoryHeap {
    uint64_t size{};  ///< size, bytes
    uint32_t flags{}; ///< flags; bit 0 for the device's own memory
};

/// VkPhysicalDeviceMemoryProperties.
struct MemoryProperties {
    uint32_t type_count{};                         ///< memoryTypeCount
    std::array<MemoryType, kMaxMemoryTypes> types; ///< memoryTypes
    uint32_t heap_count{};                         ///< memoryHeapCount
    std::array<MemoryHeap, kMaxMemoryHeaps> heaps; ///< memoryHeaps
};

static_assert(offsetof(MemoryProperties, heap_count) == 260);
static_assert(offsetof(MemoryProperties, heaps) == 264);

/// VkPhysicalDeviceMemoryProperties2.
struct MemoryProperties2 {
    int32_t type{kMemoryProperties2Type}; ///< sType
    void* next{};                         ///< pNext
    MemoryProperties properties{};        ///< memoryProperties
};

/// VkPhysicalDeviceMemoryBudgetPropertiesEXT.
struct MemoryBudget {
    int32_t type{kMemoryBudgetType};                ///< sType
    void* next{};                                   ///< pNext
    std::array<uint64_t, kMaxMemoryHeaps> budget{}; ///< heapBudget, bytes
    std::array<uint64_t, kMaxMemoryHeaps> usage{};  ///< heapUsage, bytes
};

/// The shape of vkEnumerateInstanceVersion.
using EnumerateInstanceVersion = int32_t(OA_VULKAN_CALL*)(uint32_t*);
/// The shape of vkCreateInstance.
using CreateInstance =
    int32_t(OA_VULKAN_CALL*)(const InstanceCreateInfo*, const void*, VkInstance*);
/// The shape of vkEnumeratePhysicalDevices.
using EnumeratePhysicalDevices = int32_t(OA_VULKAN_CALL*)(VkInstance, uint32_t*, VkPhysicalDevice*);
/// The shape of vkEnumerateDeviceExtensionProperties.
using EnumerateDeviceExtensions =
    int32_t(OA_VULKAN_CALL*)(VkPhysicalDevice, const char*, uint32_t*, ExtensionProperties*);
/// The shape of vkGetPhysicalDeviceMemoryProperties2.
using GetMemoryProperties2 = void(OA_VULKAN_CALL*)(VkPhysicalDevice, MemoryProperties2*);

/// Reads the head of a physical device's properties.
///
/// @param get_properties vkGetPhysicalDeviceProperties of the device's instance
/// @param device the device
/// @return the head
DevicePropertiesHead
device_properties(GetDeviceProperties get_properties, VkPhysicalDevice device) {
    alignas(DevicePropertiesHead) std::array<uint8_t, kDevicePropertiesBytes> whole{};
    get_properties(device, whole.data());
    DevicePropertiesHead head{};
    std::memcpy(&head, whole.data(), sizeof head);
    return head;
}

/// Returns a device's name from the head of its properties.
///
/// @param head the head
/// @return the name, as the device gives it
std::string_view device_name(const DevicePropertiesHead& head) {
    const char* name = head.device_name;
    return {name, static_cast<std::size_t>(std::find(name, name + kDeviceNameBytes, '\0') - name)};
}

/// The probe's own Vulkan instance and the functions it reads through,
/// made once through the Vulkan library SDL loaded and kept for the
/// process's life: making an instance takes too long to do at each reading.
/// Only the main thread reads it.
struct ProbeInstance {
    /// The vkGetInstanceProcAddr it was made through; a different one means
    /// SDL loaded the library again, and the instance is forgotten, not
    /// destroyed, as its library may be gone.
    GetInstanceProcAddress loader{};
    bool tried{};          ///< making it was tried through loader
    VkInstance instance{}; ///< null where it could not be made
    EnumeratePhysicalDevices enumerate_devices{};
    GetDeviceProperties get_properties{};
    EnumerateDeviceExtensions enumerate_extensions{};
    GetMemoryProperties2 get_memory_properties{};
};

/// Returns the probe's instance, made on the first call through the Vulkan
/// library SDL has loaded: a Vulkan 1.1 instance with no layers or
/// extensions, where the library gives 1.1.
///
/// @return the instance; its instance is null where there is none
const ProbeInstance& probe_instance() {
    static ProbeInstance cached{};
    const auto loader =
        reinterpret_cast<GetInstanceProcAddress>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (loader == nullptr)
        return cached = ProbeInstance{};
    if (cached.tried && cached.loader == loader)
        return cached;
    cached = ProbeInstance{};
    cached.loader = loader;
    cached.tried = true;
    const auto enumerate_version =
        reinterpret_cast<EnumerateInstanceVersion>(loader(nullptr, "vkEnumerateInstanceVersion"));
    uint32_t version = 0;
    if (enumerate_version == nullptr || enumerate_version(&version) != kSuccess ||
        version < kApiVersion11)
        return cached;
    const auto create = reinterpret_cast<CreateInstance>(loader(nullptr, "vkCreateInstance"));
    if (create == nullptr)
        return cached;
    ApplicationInfo application{};
    application.application_name = "render probe";
    application.api_version = kApiVersion11;
    InstanceCreateInfo info{};
    info.application = &application;
    VkInstance instance{};
    if (create(&info, nullptr, &instance) != kSuccess || instance == nullptr)
        return cached;
    cached.enumerate_devices =
        reinterpret_cast<EnumeratePhysicalDevices>(loader(instance, "vkEnumeratePhysicalDevices"));
    cached.get_properties =
        reinterpret_cast<GetDeviceProperties>(loader(instance, "vkGetPhysicalDeviceProperties"));
    cached.enumerate_extensions = reinterpret_cast<EnumerateDeviceExtensions>(
        loader(instance, "vkEnumerateDeviceExtensionProperties")
    );
    cached.get_memory_properties = reinterpret_cast<GetMemoryProperties2>(
        loader(instance, "vkGetPhysicalDeviceMemoryProperties2")
    );
    if (cached.enumerate_devices != nullptr && cached.get_properties != nullptr &&
        cached.enumerate_extensions != nullptr && cached.get_memory_properties != nullptr)
        cached.instance = instance;
    // An instance whose functions could not be found is kept, never used;
    // destroying it needs one more of them.
    return cached;
}

/// Lists the probe's instance's physical devices.
///
/// @param probe the probe's instance, made
/// @return the devices; empty where none could be listed
std::vector<VkPhysicalDevice> physical_devices(const ProbeInstance& probe) {
    uint32_t count = 0;
    if (probe.enumerate_devices(probe.instance, &count, nullptr) != kSuccess || count == 0)
        return {};
    std::vector<VkPhysicalDevice> devices(count);
    const int32_t result = probe.enumerate_devices(probe.instance, &count, devices.data());
    if (result != kSuccess && result != kIncomplete)
        return {};
    devices.resize(count);
    return devices;
}

/// Says whether a physical device supports VK_EXT_memory_budget.
///
/// @param probe the probe's instance, made
/// @param device the device
/// @return true where it lists the extension
bool supports_memory_budget(const ProbeInstance& probe, VkPhysicalDevice device) {
    uint32_t count = 0;
    if (probe.enumerate_extensions(device, nullptr, &count, nullptr) != kSuccess || count == 0)
        return false;
    std::vector<ExtensionProperties> extensions(count);
    const int32_t result = probe.enumerate_extensions(device, nullptr, &count, extensions.data());
    if (result != kSuccess && result != kIncomplete)
        return false;
    extensions.resize(count);
    return std::any_of(extensions.begin(), extensions.end(), [](const ExtensionProperties& one) {
        const char* name = one.name;
        return std::string_view(
                   name,
                   static_cast<std::size_t>(
                       std::find(name, name + kExtensionNameBytes, '\0') - name
                   )
               ) == kMemoryBudgetExtension;
    });
}

/// Reads a physical device's memory budget over its device-local heaps:
/// none for a device before Vulkan 1.1 or without VK_EXT_memory_budget.
///
/// @param probe the probe's instance, made
/// @param device the device, one of the instance's
/// @return the figures; read is false where none were given
VideoMemory memory_budget(const ProbeInstance& probe, VkPhysicalDevice device) {
    if (device_properties(probe.get_properties, device).api_version < kApiVersion11 ||
        !supports_memory_budget(probe, device))
        return {};
    MemoryBudget budget{};
    MemoryProperties2 properties{};
    properties.next = &budget;
    probe.get_memory_properties(device, &properties);
    const std::size_t heaps =
        std::min<std::size_t>(properties.properties.heap_count, kMaxMemoryHeaps);
    std::array<uint32_t, kMaxMemoryHeaps> flags{};
    for (std::size_t heap = 0; heap < heaps; ++heap)
        flags[heap] = properties.properties.heaps[heap].flags;
    return sum_device_local_heaps(
        std::span(flags.data(), heaps),
        std::span(budget.usage.data(), heaps),
        std::span(budget.budget.data(), heaps)
    );
}

/// Finds one of the probe's instance's physical devices: the one whose head
/// of properties a test accepts, or the only one there is.
///
/// @tparam Match a test of a device's head of properties
/// @param probe the probe's instance, made
/// @param match the test
/// @return the device; null where none is found
template <typename Match>
VkPhysicalDevice find_device(const ProbeInstance& probe, Match match) {
    const std::vector<VkPhysicalDevice> devices = physical_devices(probe);
    for (VkPhysicalDevice device : devices)
        if (match(device_properties(probe.get_properties, device)))
            return device;
    return devices.size() == 1 ? devices.front() : nullptr;
}

} // namespace

bool read_vulkan_adapter(SDL_Renderer* renderer, AdapterFacts& facts) {
    const SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
    auto* instance = static_cast<VkInstance>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_VULKAN_INSTANCE_POINTER, nullptr)
    );
    auto* device = static_cast<VkPhysicalDevice>(SDL_GetPointerProperty(
        properties, SDL_PROP_RENDERER_VULKAN_PHYSICAL_DEVICE_POINTER, nullptr
    ));
    if (instance == nullptr || device == nullptr)
        return false;
    const auto get_address =
        reinterpret_cast<GetInstanceProcAddress>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (get_address == nullptr)
        return false;
    const auto get_properties = reinterpret_cast<GetDeviceProperties>(
        get_address(instance, "vkGetPhysicalDeviceProperties")
    );
    if (get_properties == nullptr)
        return false;
    const DevicePropertiesHead head = device_properties(get_properties, device);
    const char* name = head.device_name;
    facts.adapter.assign(name, std::find(name, name + kDeviceNameBytes, '\0'));
    facts.vendor_id = head.vendor_id;
    facts.device_id = head.device_id;
    facts.software_flag = head.device_type == kCpuDeviceType;
    facts.device_texture_limit = head.limits.max_image_dimension_2d;
    return !facts.adapter.empty();
}

VideoMemory read_vulkan_memory(SDL_Renderer* renderer) {
    const SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
    auto* instance = static_cast<VkInstance>(
        SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_VULKAN_INSTANCE_POINTER, nullptr)
    );
    auto* device = static_cast<VkPhysicalDevice>(SDL_GetPointerProperty(
        properties, SDL_PROP_RENDERER_VULKAN_PHYSICAL_DEVICE_POINTER, nullptr
    ));
    const auto get_address =
        reinterpret_cast<GetInstanceProcAddress>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (instance == nullptr || device == nullptr || get_address == nullptr)
        return {};
    const auto get_properties = reinterpret_cast<GetDeviceProperties>(
        get_address(instance, "vkGetPhysicalDeviceProperties")
    );
    if (get_properties == nullptr)
        return {};
    // SDL's device, found among the probe's instance's by its identifiers
    // and its name.
    const DevicePropertiesHead sdl_device = device_properties(get_properties, device);
    const ProbeInstance& probe = probe_instance();
    if (probe.instance == nullptr)
        return {};
    VkPhysicalDevice same = find_device(probe, [&](const DevicePropertiesHead& head) {
        return head.vendor_id == sdl_device.vendor_id && head.device_id == sdl_device.device_id &&
               device_name(head) == device_name(sdl_device);
    });
    return same != nullptr ? memory_budget(probe, same) : VideoMemory{};
}

VideoMemory read_vulkan_memory_by_name(std::string_view adapter) {
    const ProbeInstance& probe = probe_instance();
    if (probe.instance == nullptr)
        return {};
    VkPhysicalDevice named = find_device(probe, [&](const DevicePropertiesHead& head) {
        return !adapter.empty() && clean_name(device_name(head)) == adapter;
    });
    return named != nullptr ? memory_budget(probe, named) : VideoMemory{};
}

bool list_vulkan_cards(std::vector<ListedCard>& listed) {
    // The video driver loads the Vulkan library, or keeps the one SDL's own
    // Vulkan renderer loaded; one without Vulkan, such as the dummy driver,
    // lists nothing.
    if (!SDL_Vulkan_LoadLibrary(nullptr))
        return false;
    const auto get_address =
        reinterpret_cast<GetInstanceProcAddress>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    const bool answered = get_address != nullptr && list_with(get_address, listed);
    SDL_Vulkan_UnloadLibrary();
    return answered;
}

} // namespace oa::platform::render_probe::readers
