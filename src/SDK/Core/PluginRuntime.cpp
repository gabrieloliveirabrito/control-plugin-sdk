#include "SDK/Core/PluginRuntime.h"

#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Graphics/NativeTextOverlay.h"
#include "SDK/Graphics/TextOverlay.h"

#include <atomic>
#include <exception>

namespace
{
    struct GameModuleVariant
    {
        const char *coreModule;
        const char *rendererModule;
        const char *description;
    };

    constexpr GameModuleVariant kGameModuleVariants[] = {
        {"coregame_rmdwin10_f.dll",
         "renderer_rmdwin10_f.dll",
         "DirectX 12 (win10)"},
        {"coregame_rmdwin7_f.dll",
         "renderer_rmdwin7_f.dll",
         "DirectX 11 (win7)"},
    };

    enum class ModuleWaitResult
    {
        Found,
        Timeout,
        Canceled
    };

    std::atomic<PluginState> g_state{PluginState::Starting};
    HANDLE g_stopEvent = nullptr;
    HANDLE g_thread = nullptr;
    PluginRuntime::Configuration g_configuration;

    static Logger logger("Plugin Runtime");

    ModuleWaitResult WaitForGameModules(
        DWORD timeoutMs,
        HANDLE stopEvent,
        const char *&outDescription)
    {
        outDescription = nullptr;
        const ULONGLONG start = GetTickCount64();

        for (;;)
        {
            if (stopEvent != nullptr &&
                WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0)
            {
                return ModuleWaitResult::Canceled;
            }

            for (const GameModuleVariant &variant : kGameModuleVariants)
            {
                if (GetModuleHandleA(variant.coreModule) != nullptr &&
                    GetModuleHandleA(variant.rendererModule) != nullptr)
                {
                    outDescription = variant.description;
                    return ModuleWaitResult::Found;
                }
            }

            if (GetTickCount64() - start >= timeoutMs)
                return ModuleWaitResult::Timeout;

            Sleep(50);
        }
    }

    bool CallInitialize(const PluginRuntime::Configuration &configuration)
    {
        try
        {
            return configuration.initialize != nullptr &&
                   configuration.initialize();
        }
        catch (const std::exception &exception)
        {
            logger.Error(
                "Plugin initialize callback threw: %s",
                exception.what());
        }
        catch (...)
        {
            logger.Error(
                "Plugin initialize callback threw an unknown exception");
        }

        return false;
    }

    void CallUpdate(const PluginRuntime::Configuration &configuration)
    {
        if (configuration.update == nullptr)
            return;

        try
        {
            configuration.update();
        }
        catch (const std::exception &exception)
        {
            logger.Error(
                "Plugin update callback threw: %s",
                exception.what());
        }
        catch (...)
        {
            logger.Error(
                "Plugin update callback threw an unknown exception");
        }
    }

    void CallShutdown(const PluginRuntime::Configuration &configuration)
    {
        if (configuration.shutdown == nullptr)
            return;

        try
        {
            configuration.shutdown();
        }
        catch (const std::exception &exception)
        {
            logger.Error(
                "Plugin shutdown callback threw: %s",
                exception.what());
        }
        catch (...)
        {
            logger.Error(
                "Plugin shutdown callback threw an unknown exception");
        }
    }
}

bool PluginRuntime::Start(const Configuration &configuration)
{
    if (g_thread != nullptr)
        return true;

    if (configuration.pluginName == nullptr ||
        configuration.pluginName[0] == '\0' ||
        configuration.initialize == nullptr)
    {
        g_state.store(PluginState::Failed);
        return false;
    }

    g_configuration = configuration;
    if (g_configuration.updateIntervalMs == 0)
        g_configuration.updateIntervalMs = 20;

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (g_stopEvent == nullptr)
    {
        g_state.store(PluginState::Failed);
        return false;
    }

    g_state.store(PluginState::Starting);

    HANDLE thread = CreateThread(
        nullptr,
        0,
        &PluginRuntime::ThreadEntry,
        nullptr,
        0,
        nullptr);

    if (thread == nullptr)
    {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        g_state.store(PluginState::Failed);
        return false;
    }

    g_thread = thread;
    return true;
}

void PluginRuntime::RequestStop()
{
    if (g_stopEvent != nullptr)
        SetEvent(g_stopEvent);

    const PluginState current = g_state.load();
    if (current == PluginState::WaitingForGame ||
        current == PluginState::Initializing ||
        current == PluginState::Running)
    {
        g_state.store(PluginState::Stopping);
    }
}

bool PluginRuntime::WaitForStop(DWORD timeoutMs)
{
    if (g_thread == nullptr)
    {
        if (g_stopEvent != nullptr)
        {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        return true;
    }

    const DWORD result = WaitForSingleObject(g_thread, timeoutMs);
    if (result != WAIT_OBJECT_0)
        return false;

    CloseHandle(g_thread);
    g_thread = nullptr;

    if (g_stopEvent != nullptr)
    {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }

    return true;
}

PluginState PluginRuntime::GetState()
{
    return g_state.load();
}

bool PluginRuntime::IsRunning()
{
    return g_state.load() == PluginState::Running;
}

bool PluginRuntime::IsStopRequested()
{
    return g_stopEvent != nullptr &&
           WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0;
}

const char *PluginRuntime::StateToString(PluginState state)
{
    switch (state)
    {
    case PluginState::Starting: return "Starting";
    case PluginState::WaitingForGame: return "WaitingForGame";
    case PluginState::Initializing: return "Initializing";
    case PluginState::Running: return "Running";
    case PluginState::Stopping: return "Stopping";
    case PluginState::Stopped: return "Stopped";
    case PluginState::Failed: return "Failed";
    }
    return "Unknown";
}

DWORD WINAPI PluginRuntime::ThreadEntry(LPVOID)
{
    PluginRuntime::ThreadMain();
    return 0;
}

void PluginRuntime::ThreadMain()
{
    OutputDebugStringA("[ControlPluginSDK] PluginRuntime thread started\n");

    if (Logger::Init(g_configuration.pluginName) != 0)
    {
        g_state.store(PluginState::Failed);
        return;
    }

    PluginState finalState = PluginState::Failed;

    struct RuntimeCleanup
    {
        PluginState &finalState;
        bool sdkInitialized = false;
        bool pluginInitialized = false;

        ~RuntimeCleanup()
        {
            if (pluginInitialized)
                CallShutdown(g_configuration);

            // Overlays are SDK modules; always hide them before hooks go away.
            TextOverlay::SetVisible(false);
            NativeTextOverlay::SetVisible(false);

            if (sdkInitialized)
                ControlSDK::Shutdown();

            if (Logger::IsInitialized())
            {
                Logger::Flush();
                Logger::Close();
            }

            g_state.store(finalState);
        }
    };

    {
        RuntimeCleanup cleanup{finalState};

        logger.Info("Plugin started");

        // Do not initialize DirectX devices or hooks inside DllMain: doing so
        // under the loader lock can deadlock or crash the game (especially on
        // Wine/gamescope). Wait for the game modules first.
        g_state.store(PluginState::WaitingForGame);

        const char *moduleDescription = nullptr;
        const ModuleWaitResult waitResult = WaitForGameModules(
            g_configuration.moduleWaitTimeoutMs,
            g_stopEvent,
            moduleDescription);

        if (waitResult == ModuleWaitResult::Canceled)
        {
            finalState = PluginState::Stopped;
            return;
        }

        if (waitResult == ModuleWaitResult::Timeout)
        {
            logger.Error(
                "Game modules did not load within %lu ms; plugin aborted",
                static_cast<unsigned long>(
                    g_configuration.moduleWaitTimeoutMs));
            finalState = PluginState::Failed;
            return;
        }

        logger.Info("Game modules detected: %s", moduleDescription);

        g_state.store(PluginState::Initializing);

        if (!ControlSDK::Initialize())
        {
            finalState = PluginState::Failed;
            return;
        }
        cleanup.sdkInitialized = true;

        if (!CallInitialize(g_configuration))
        {
            finalState = PluginState::Failed;
            return;
        }
        cleanup.pluginInitialized = true;

        // Another thread may have asked to stop while initialization ran.
        if (IsStopRequested())
        {
            finalState = PluginState::Stopped;
            return;
        }

        g_state.store(PluginState::Running);

        while (!IsStopRequested())
        {
            CallUpdate(g_configuration);

            if (WaitForSingleObject(
                    g_stopEvent,
                    g_configuration.updateIntervalMs) == WAIT_OBJECT_0)
            {
                break;
            }
        }

        g_state.store(PluginState::Stopping);
        logger.Info("Plugin stopping");
        finalState = PluginState::Stopped;
    }
}
