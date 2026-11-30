// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Metal renderer's adapter on Apple systems: the name of the device of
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

#include <string>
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

} // namespace oa::platform::render_probe::readers
