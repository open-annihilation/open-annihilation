// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Metal renderer's adapter on Apple systems: the name of the device of
// the layer SDL draws into, and the memory a Metal device holds and may
// hold, asked by Objective-C messages, so no Metal header is needed; SDL's
// own library already brings in Metal, whose functions that list the
// system's devices are looked up among the loaded libraries.
// the layer SDL draws into, asked by Objective-C messages, so no Metal
// header is needed; SDL's own library already brings in Metal. The
// machine's Metal devices are listed through Metal's functions, looked up
// in the process.
#include "readers.hpp"

#import <Foundation/Foundation.h>
#include <TargetConditionals.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace oa::platform::render_probe::readers {
namespace {

/// The shape of a message that takes nothing and returns an object.
using ObjectMessage = id (*)(id, SEL);

/// Sends an object a message that takes nothing and returns an object.
///
/// @param receiver the object; nil returns nil
/// @param name the message's name
/// @return what it returned; nil when the object does not answer it
id send_object_message(id receiver, const char* name) {
    if (receiver == nil)
        return nil;
    const SEL selector = sel_registerName(name);
    if (![receiver respondsToSelector:selector])
        return nil;
    return reinterpret_cast<ObjectMessage>(objc_msgSend)(receiver, selector);
}

/// Sends an object a message that takes nothing and returns a whole number
/// or a BOOL, widened.
///
/// @tparam Result the type the message returns
/// @param receiver the object, not nil
/// @param name the message's name
/// @param[out] result what it returned, where it answers the message
/// @return false when the object does not answer it
template <typename Result>
bool send_number_message(id receiver, const char* name, Result& result) {
    const SEL selector = sel_registerName(name);
    if (![receiver respondsToSelector:selector])
        return false;
    using NumberMessage = Result (*)(id, SEL);
    result = reinterpret_cast<NumberMessage>(objc_msgSend)(receiver, selector);
    return true;
}

/// Reads a Metal device's memory: the bytes it has allocated, the working
/// set the system recommends for it, and whether it shares the system's
/// memory. MTLDevice objects are one per graphics processor in a process,
/// so the bytes allocated are the whole process's on it.
///
/// @param device the device; nil reads nothing
/// @return the figures; read is false where the device does not give them
VideoMemory metal_device_memory(id device) {
    VideoMemory memory{};
    if (device == nil)
        return memory;
    NSUInteger allocated = 0;
    if (!send_number_message(device, "currentAllocatedSize", allocated))
        return memory;
    memory.used = allocated;
    uint64_t working_set = 0;
    if (send_number_message(device, "recommendedMaxWorkingSetSize", working_set))
        memory.available = working_set;
    BOOL unified = NO;
    if (send_number_message(device, "hasUnifiedMemory", unified))
        memory.unified = unified == YES;
    memory.read = true;
    return memory;
}

/// Returns a Metal device's name, cleaned as the probe cleans names.
///
/// @param device the device
/// @return the name; empty where it gives none
std::string metal_device_name(id device) {
    id name = send_object_message(device, "name");
    if (name == nil || ![name isKindOfClass:[NSString class]])
        return {};
    NSString* string = name;
    const char* text = [string UTF8String];
    return text != nullptr ? clean_name(text) : std::string();
}

/// Gives up the reference a Create or Copy function handed out.
///
/// @param object the object; nil gives up nothing
void release_owned(id object) {
    if (object == nil)
        return;
#if __has_feature(objc_arc)
    CFRelease((__bridge CFTypeRef)object);
#else
    [object release];
#endif
}

/// The shape of MTLCopyAllDevices and MTLCreateSystemDefaultDevice, which
/// hand out a reference the caller owns.
using OwnedObjectFunction = id (*)();

/// Looks up a function of Metal among the libraries the process has loaded.
///
/// @param name the function's name
/// @return the function; null where Metal is not loaded
OwnedObjectFunction metal_function(const char* name) {
    return reinterpret_cast<OwnedObjectFunction>(dlsym(RTLD_DEFAULT, name));
}

/// Returns the name of a Metal device.
///
/// @param device the device
/// @return its name in UTF-8; empty where it gives none
std::string metal_device_name(id device) {
    id name = send_object_message(device, "name");
    if (name == nil || ![name isKindOfClass:[NSString class]])
        return {};
    NSString* string = name;
    const char* text = [string UTF8String];
    return text != nullptr ? std::string(text) : std::string();
}

/// The shape of MTLCopyAllDevices and MTLCreateSystemDefaultDevice, each of
/// which returns an object the caller releases.
using MetalFunction = id (*)();

/// Looks up a Metal function in the process.
///
/// @param name its name
/// @return the function; null where Metal is not loaded
MetalFunction metal_function(const char* name) {
    return reinterpret_cast<MetalFunction>(dlsym(RTLD_DEFAULT, name));
}

} // namespace

bool list_metal_cards(std::vector<ListedCard>& listed) {
    @autoreleasepool {
#if TARGET_OS_OSX
        // Every device the Mac has, built-in, separate and external.
        if (const MetalFunction copy_all = metal_function("MTLCopyAllDevices")) {
            id devices = copy_all();
            if (devices == nil || ![devices isKindOfClass:[NSArray class]]) {
                [devices release];
                return false;
            }
            for (id device in static_cast<NSArray*>(devices))
                if (std::string name = metal_device_name(device); !name.empty())
                    listed.push_back({std::move(name), 0, 0, false});
            [devices release];
            return true;
        }
#endif
        // iOS and a Mac without the list have the one device.
        const MetalFunction create_default = metal_function("MTLCreateSystemDefaultDevice");
        if (create_default == nullptr)
            return false;
        id device = create_default();
        if (device == nil)
            return false;
        if (std::string name = metal_device_name(device); !name.empty())
            listed.push_back({std::move(name), 0, 0, false});
        [device release];
        return true;
    }
}

bool read_metal_adapter(SDL_Renderer* renderer, AdapterFacts& facts) {
    @autoreleasepool {
        void* layer = SDL_GetRenderMetalLayer(renderer);
        if (layer == nullptr)
            return false;
        id device = send_object_message(static_cast<id>(layer), "device");
        id name = send_object_message(device, "name");
        if (name == nil || ![name isKindOfClass:[NSString class]])
            return false;
        NSString* string = name;
        const char* text = [string UTF8String];
        if (text == nullptr)
            return false;
        facts.adapter = text;
        return !facts.adapter.empty();
    }
}

VideoMemory read_metal_memory(SDL_Renderer* renderer) {
    @autoreleasepool {
        void* layer = SDL_GetRenderMetalLayer(renderer);
        if (layer == nullptr)
            return {};
        return metal_device_memory(send_object_message(static_cast<id>(layer), "device"));
    }
}

VideoMemory read_metal_memory_by_name(std::string_view adapter) {
    @autoreleasepool {
        VideoMemory memory{};
        if (const OwnedObjectFunction copy_all = metal_function("MTLCopyAllDevices");
            copy_all != nullptr) {
            id devices = copy_all();
            if (devices != nil && [devices isKindOfClass:[NSArray class]]) {
                NSArray* list = devices;
                id chosen = nil;
                for (id device in list)
                    if (!adapter.empty() && metal_device_name(device) == adapter) {
                        chosen = device;
                        break;
                    }
                if (chosen == nil && [list count] == 1)
                    chosen = [list objectAtIndex:0];
                memory = metal_device_memory(chosen);
            }
            release_owned(devices);
            return memory;
        }
        // Without the list, the system's default device where it is the one
        // named.
        if (const OwnedObjectFunction create_default =
                metal_function("MTLCreateSystemDefaultDevice");
            create_default != nullptr) {
            id device = create_default();
            if (adapter.empty() || metal_device_name(device) == adapter)
                memory = metal_device_memory(device);
            release_owned(device);
        }
        return memory;
    }
}

} // namespace oa::platform::render_probe::readers
