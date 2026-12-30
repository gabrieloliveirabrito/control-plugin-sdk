#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Game/Player/PlayerAvatar.h"
#include "SDK/Graphics/NativeTextOverlay.h"
#include "SDK/Graphics/TextOverlay.h"
#include "SDK/Hook/Hook.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <functional>

namespace
{
    constexpr std::size_t kMaxHookModules = 32;

    struct HookModuleEntry
    {
        const char *name;
        ControlSDK::ModuleInstallFn install;
        ControlSDK::ModuleRemoveFn remove;
    };

    struct HookRegistry
    {
        std::mutex mutex;
        HookModuleEntry entries[kMaxHookModules]{};
        std::size_t count = 0;
    };

    HookRegistry &GetRegistry()
    {
        static HookRegistry registry;
        return registry;
    }

    std::mutex &GetLifecycleMutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    Logger &GetControlSdkLogger()
    {
        static Logger logger("ControlSDK");
        return logger;
    }

    std::atomic<bool> g_initialized{false};

    std::size_t CopyModules(HookModuleEntry *destination, std::size_t capacity)
    {
        HookRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);

        const std::size_t count =
            registry.count < capacity ? registry.count : capacity;

        for (std::size_t i = 0; i < count; ++i)
            destination[i] = registry.entries[i];

        return count;
    }
}

// Built-in modules register themselves with HOOK_REGISTER in their own .cpp
// files. Referencing one symbol from each module keeps those object files from
// being discarded when this SDK is consumed as a static library.
namespace
{
    [[maybe_unused]] ControlSDK::ModuleInstallFn volatile
        g_playerAvatarAnchor = &PlayerAvatar::InstallHooks;
    [[maybe_unused]] ControlSDK::ModuleInstallFn volatile
        g_textOverlayAnchor = &TextOverlay::InstallHooks;
    [[maybe_unused]] ControlSDK::ModuleInstallFn volatile
        g_nativeTextOverlayAnchor = &NativeTextOverlay::InstallHooks;
}

bool ControlSDK::RegisterHookModule(
    const char *name,
    ModuleInstallFn install,
    ModuleRemoveFn remove)
{
    if (name == nullptr || name[0] == '\\0' ||
        install == nullptr || remove == nullptr)
    {
        return false;
    }

    HookRegistry &registry = GetRegistry();
    std::lock_guard<std::mutex> lock(registry.mutex);

    for (std::size_t i = 0; i < registry.count; ++i)
    {
        if (registry.entries[i].name != nullptr &&
            std::strcmp(registry.entries[i].name, name) == 0)
        {
            return true;
        }
    }

    if (registry.count >= kMaxHookModules)
        return false;

    registry.entries[registry.count].name = name;
    registry.entries[registry.count].install = install;
    registry.entries[registry.count].remove = remove;
    ++registry.count;
    return true;
}

bool ControlSDK::Initialize()
{
    std::lock_guard<std::mutex> lifecycleLock(GetLifecycleMutex());

    if (g_initialized.load())
        return true;

    Logger &logger = GetControlSdkLogger();

    if (!Hook::Initialize())
    {
        logger.Error("Failed to initialize MinHook");
        return false;
    }

    HookModuleEntry modules[kMaxHookModules]{};
    const std::size_t moduleCount = CopyModules(modules, kMaxHookModules);

    std::size_t installedCount = 0;

    for (std::size_t i = 0; i < moduleCount; ++i)
    {
        const HookModuleEntry &module = modules[i];
        if (module.install == nullptr)
            continue;

        if (!module.install())
        {
            logger.Error(
                "Failed to install hook module '%s'; rolling back",
                module.name != nullptr ? module.name : "<unnamed>");

            for (std::size_t j = installedCount; j > 0; --j)
            {
                const HookModuleEntry &installed = modules[j - 1];
                if (installed.remove != nullptr)
                    installed.remove();
            }

            Hook::Uninitialize();
            return false;
        }

        logger.Info(
            "Installed hook module '%s'",
            module.name != nullptr ? module.name : "<unnamed>");
        ++installedCount;
    }

    g_initialized.store(true);
    logger.Info(
        "ControlSDK initialized with %u hook module(s)",
        static_cast<unsigned int>(installedCount));
    return true;
}

void ControlSDK::Shutdown()
{
    std::lock_guard<std::mutex> lifecycleLock(GetLifecycleMutex());

    if (!g_initialized.load())
        return;

    Logger &logger = GetControlSdkLogger();

    HookModuleEntry modules[kMaxHookModules]{};
    const std::size_t moduleCount = CopyModules(modules, kMaxHookModules);

    for (std::size_t i = moduleCount; i > 0; --i)
    {
        const HookModuleEntry &module = modules[i - 1];
        if (module.remove != nullptr)
        {
            // Invoking the stored function pointer
            module.remove();
            GetControlSdkLogger().Info(
                "Removed hook module '%s'",
                module.name != nullptr ? module.name : "<unnamed>");
        }
    }

    Hook::Uninitialize();
    g_initialized.store(false);
    logger.Info("ControlSDK shut down");
}

bool ControlSDK::IsInitialized()
{
    return g_initialized.load();
}

std::size_t ControlSDK::GetRegisteredModuleCount()
{
    HookRegistry &registry = GetRegistry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    return registry.count;
}

// =========================================================================
// NEW IMPLEMENTATIONS FOR PLUGIN LIFECYCLE CONTROL
// =========================================================================

bool ControlSDK::RegisterUpdateCallback(UpdateCallback callback)
{
    static std::mutex callbackMutex;
    std::lock_guard<std::mutex> lock(callbackMutex);

    if (callback == nullptr)
        return false;

    // Store the callback safely. Overwrites previous one.
    s_updateCallback = callback;
    return true;
}

bool ControlSDK::Attach()
{
    // 1. Check SDK initialization
    if (!Initialize())
    {
        GetControlSdkLogger().Error("Cannot attach: SDK is not initialized.");
        return false;
    }

    // 2. Check if a callback has been set by the plugin
    std::lock_guard<std::mutex> lock(GetLifecycleMutex());
    if (s_updateCallback == nullptr)
    {
        GetControlSdkLogger().Warn("Cannot attach: Plugin has not set the update callback via RegisterUpdateCallback.");
        return false;
    }

    // 3. Start the internal loop (conceptually managed by the SDK's thread)
    // We simply report success here, signaling that the SDK is now responsible for the update loop.
    GetControlSdkLogger().Info("ControlSDK successfully attached. Update cycle is now managed by the SDK.");
    return true;
}

void ControlSDK::Detach()
{
    // 1. Clear the callback
    {
        std::lock_guard<std::mutex> lock(GetLifecycleMutex());
        s_updateCallback = nullptr;
    }

    // 2. Signal the SDK to clean up
    Shutdown();
    GetControlSdkLogger().Info("ControlSDK successfully detached.");
}

void ControlSDK::InternalUpdateCycle()
{
    // This function would be called repeatedly by the SDK's dedicated background thread.
    // It runs the plugin's registered update logic.
    std::lock_guard<std::mutex> lock(GetLifecycleMutex());
    if (s_updateCallback != nullptr)
    {
        // Execute the plugin's logic callback
        s_updateCallback();
    }
}

std::function<void()> ControlSDK::s_updateCallback = nullptr;