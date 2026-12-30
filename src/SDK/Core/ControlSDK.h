#ifndef CONTROL_SDK_H
#define CONTROL_SDK_H

#include <functional>
#include <cstddef>

/**
 * Global SDK entry point.
 *
 * Owns the MinHook lifecycle and the registry of hook modules. Plugins should
 * call Initialize once on load and Shutdown once on unload.
 */
class ControlSDK
{
public:
    using ModuleInstallFn = bool (*)();
    using ModuleRemoveFn = void (*)();
    using UpdateCallback = std::function<void()>;

    /**
     * Registers a hook module. Registration only stores metadata and is safe
     * to run during static initialization; actual hooks are installed later
     * by ControlSDK::Initialize().
     */
    static bool RegisterHookModule(
        const char *name,
        ModuleInstallFn install,
        ModuleRemoveFn remove);

    /**
     * Registers a class that exposes static InstallHooks()/RemoveHooks().
     *
     * The class must provide:
     *   static bool InstallHooks();
     *   static void RemoveHooks();
     *
     * Place this macro in a .cpp file (or any translation unit that is actually
     * linked into the final module) to avoid duplicate registrations.
     */
    template <typename T>
    static bool RegisterHookModule(const char *name)
    {
        return RegisterHookModule(name, &T::InstallHooks, &T::RemoveHooks);
    }

    static bool Initialize();
    static void Shutdown();
    static bool IsInitialized();
    static std::size_t GetRegisteredModuleCount();

    /**
     * Registers the callback function to be called every update cycle by the SDK.
     * This function is called by the SDK's internal update loop.
     */
    static bool RegisterUpdateCallback(UpdateCallback callback);

    /**
     * Initiates the plugin's main loop management within the SDK.
     * The plugin should set its update callback *before* calling this.
     * This method will start the continuous update cycle managed by the SDK.
     */
    static bool Attach();

    /**
     * Signals the SDK to detach the plugin, cleaning up hooks and stopping the update loop.
     */
    static void Detach();
    
    // Internal state management for the update loop
    static void InternalUpdateCycle();

private:
    static std::function<void()> s_updateCallback;

};

/**
 * Registers a hook module class below its declaration.
 *
 * The class must provide:
 *   static bool InstallHooks();
 *   static void RemoveHooks();
 *
 * Place this macro in a .cpp file (or any translation unit that is actually
 * linked into the final module) to avoid duplicate registrations.
 */
#define HOOK_REGISTER(ClassName)                                             \
    namespace                                                                \
    {                                                                        \
        struct ClassName##_HookRegistration                                  \
        {                                                                    \
            ClassName##_HookRegistration()                                   \
            {                                                                \
                ControlSDK::RegisterHookModule<ClassName>(#ClassName);       \
            }                                                                \
        };                                                                   \
        [[maybe_unused]] static ClassName##_HookRegistration                 \
            g_##ClassName##_HookRegistration;                                \
    }

#endif // CONTROL_SDK_H