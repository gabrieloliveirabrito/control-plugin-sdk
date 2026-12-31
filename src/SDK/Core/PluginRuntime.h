#ifndef PLUGIN_RUNTIME_H
#define PLUGIN_RUNTIME_H

#include <windows.h>

/**
 * Plugin lifecycle state machine owned by the SDK.
 *
 * The plugin only supplies execution callbacks; this runtime manages the
 * worker thread, stop event, game-module wait, ControlSDK initialization and
 * teardown, logger lifetime and overlay shutdown.
 */
enum class PluginState
{
    Starting,
    WaitingForGame,
    Initializing,
    Running,
    Stopping,
    Stopped,
    Failed
};

class PluginRuntime
{
public:
    using InitializeFn = bool (*)();
    using UpdateFn = void (*)();
    using ShutdownFn = void (*)();

    struct Configuration
    {
        const char *pluginName = nullptr;
        InitializeFn initialize = nullptr;
        UpdateFn update = nullptr;
        ShutdownFn shutdown = nullptr;
        DWORD moduleWaitTimeoutMs = 15000;
        DWORD updateIntervalMs = 20;
    };

    static constexpr DWORD kShutdownTimeoutMs = 5000;

    /**
     * Starts the plugin worker thread. Safe to call from DllMain: it only
     * creates the thread and stop event, all heavy work runs on the thread.
     */
    static bool Start(const Configuration &configuration);

    /** Requests cooperative shutdown of the worker thread. */
    static void RequestStop();

    /** Waits for the worker thread to finish and releases its handles. */
    static bool WaitForStop(DWORD timeoutMs = kShutdownTimeoutMs);

    static PluginState GetState();
    static bool IsRunning();
    static bool IsStopRequested();
    static const char *StateToString(PluginState state);

private:
    static DWORD WINAPI ThreadEntry(LPVOID);
    static void ThreadMain();
};

/**
 * Emits the minimal DllMain for a plugin DLL and registers its callbacks.
 *
 * Example:
 *   PLUGIN_REGISTER("My Plugin", InitializePlugin, UpdatePlugin, ShutdownPlugin);
 */
#define PLUGIN_REGISTER(PluginNameLiteral, InitializeFnPtr, UpdateFnPtr, ShutdownFnPtr) \
    namespace                                                                            \
    {                                                                                    \
        PluginRuntime::Configuration GetPluginRuntimeConfiguration()                     \
        {                                                                                \
            PluginRuntime::Configuration configuration;                                  \
            configuration.pluginName = PluginNameLiteral;                                \
            configuration.initialize = InitializeFnPtr;                                  \
            configuration.update = UpdateFnPtr;                                          \
            configuration.shutdown = ShutdownFnPtr;                                      \
            return configuration;                                                        \
        }                                                                                \
    }                                                                                    \
    BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved)                 \
    {                                                                                    \
        if (reason == DLL_PROCESS_ATTACH)                                                \
        {                                                                                \
            DisableThreadLibraryCalls(module);                                           \
            return PluginRuntime::Start(GetPluginRuntimeConfiguration()) ? TRUE : FALSE; \
        }                                                                                \
                                                                                         \
        if (reason == DLL_PROCESS_DETACH)                                                \
        {                                                                                \
            PluginRuntime::RequestStop();                                                \
            if (reserved == nullptr)                                                     \
                PluginRuntime::WaitForStop();                                            \
        }                                                                                \
                                                                                         \
        return TRUE;                                                                     \
    }

#endif // PLUGIN_RUNTIME_H
