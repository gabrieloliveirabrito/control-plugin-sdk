#include "SDK/Hook/Hook.h"

#include <SDK/Core/Logger.h>
#include <SDK/Dumper/MemoryDumper.h>

#include <atomic>
#include <mutex>

namespace
{
    // Function-local logger avoids static destruction order issues
    Logger &GetHookLogger()
    {
        static Logger logger("Hook");
        return logger;
    }

    std::atomic<int> s_activeHooks{0};
}

// Initialize static members
bool Hook::s_initialized = false;
bool Hook::s_ownsInitialization = false;
MH_STATUS Hook::s_initializationStatus = MH_ERROR_NOT_INITIALIZED;

// Instance lifecycle
Hook::Hook()
    : m_target(nullptr),
      m_detour(nullptr),
      m_original(nullptr),
      m_created(false),
      m_enabled(false),
      m_lastStatus(MH_OK)
{
}

Hook::~Hook()
{
    if (m_created)
    {
        // Best-effort cleanup; Remove updates the last status for logging
        Remove();
    }
}

// Singleton instance access (kept for backwards compatibility)
Hook &Hook::GetInstance()
{
    static Hook instance;
    return instance;
}

// --- Initialization and State Management ---

bool Hook::Initialize()
{
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);

    if (s_initialized)
        return true;

    const MH_STATUS status = MH_Initialize();
    s_initializationStatus = status;

    if (status == MH_OK)
    {
        s_initialized = true;
        s_ownsInitialization = true;
        GetHookLogger().Info("MinHook initialized successfully");
        return true;
    }

    if (status == MH_ERROR_ALREADY_INITIALIZED)
    {
        // Another component already initialized MinHook; do not take ownership
        s_initialized = true;
        s_ownsInitialization = false;
        s_initializationStatus = MH_OK;
        GetHookLogger().Info("MinHook was already initialized externally");
        return true;
    }

    GetHookLogger().Error(
        "MinHook initialization failed: %s",
        StatusToString(status));
    return false;
}

bool Hook::Uninitialize()
{
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);

    if (!s_initialized)
        return true;

    if (!s_ownsInitialization)
    {
        GetHookLogger().Warn(
            "MinHook is owned by another component; skipping uninitialization");
        return true;
    }

    if (s_activeHooks.load() > 0)
    {
        GetHookLogger().Warn(
            "Cannot uninitialize MinHook while %d hook(s) are still created",
            s_activeHooks.load());
        return false;
    }

    const MH_STATUS status = MH_Uninitialize();
    s_initializationStatus = status;

    if (status != MH_OK)
    {
        GetHookLogger().Error(
            "MinHook uninitialization failed: %s",
            StatusToString(status));
        return false;
    }

    s_initialized = false;
    s_ownsInitialization = false;
    s_initializationStatus = MH_ERROR_NOT_INITIALIZED;
    GetHookLogger().Info("MinHook uninitialized successfully");
    return true;
}

bool Hook::IsInitialized()
{
    return s_initialized;
}

MH_STATUS Hook::GetInitializationStatus()
{
    return s_initializationStatus;
}

const char *Hook::StatusToString(MH_STATUS status)
{
    const char *text = MH_StatusToString(status);
    return text != nullptr ? text : "MH_UNKNOWN";
}

// --- Hook Lifecycle ---

bool Hook::Create(void *targetAddress, void *detourFunction)
{
    if (m_created)
    {
        m_lastStatus = MH_ERROR_ALREADY_CREATED;
        GetHookLogger().Warn(
            "Hook for %p is already created",
            targetAddress);
        return false;
    }

    if (targetAddress == nullptr || detourFunction == nullptr)
    {
        m_lastStatus = MH_ERROR_FUNCTION_NOT_FOUND;
        GetHookLogger().Error(
            "Hook creation rejected: target=%p detour=%p",
            targetAddress,
            detourFunction);
        return false;
    }

    if (!MemoryDumper::IsReadable(targetAddress, 1))
    {
        m_lastStatus = MH_ERROR_NOT_EXECUTABLE;
        GetHookLogger().Error(
            "Hook creation rejected: target %p is not readable",
            targetAddress);
        return false;
    }

    if (!MemoryDumper::IsReadable(detourFunction, 1))
    {
        m_lastStatus = MH_ERROR_FUNCTION_NOT_FOUND;
        GetHookLogger().Error(
            "Hook creation rejected: detour %p is not readable",
            detourFunction);
        return false;
    }

    if (!Initialize())
    {
        m_lastStatus = s_initializationStatus;
        GetHookLogger().Error(
            "Cannot create hook at %p: MinHook is not initialized (%s)",
            targetAddress,
            StatusToString(m_lastStatus));
        return false;
    }

    m_target = targetAddress;
    m_detour = detourFunction;
    m_original = nullptr;

    m_lastStatus = MH_CreateHook(m_target, m_detour, &m_original);

    if (m_lastStatus != MH_OK)
    {
        GetHookLogger().Error(
            "MH_CreateHook failed for target %p (detour %p): %s",
            targetAddress,
            detourFunction,
            StatusToString(m_lastStatus));
        m_target = nullptr;
        m_detour = nullptr;
        m_original = nullptr;
        return false;
    }

    m_created = true;
    s_activeHooks.fetch_add(1);
    GetHookLogger().Info(
        "Created hook: target=%p detour=%p original=%p",
        m_target,
        m_detour,
        m_original);
    return true;
}

bool Hook::CreateAndEnable(void *targetAddress, void *detourFunction)
{
    if (!Create(targetAddress, detourFunction))
        return false;

    if (!Enable())
    {
        // Roll back the created hook so the caller does not keep a half state
        Remove();
        return false;
    }

    return true;
}

bool Hook::Enable()
{
    if (!m_created)
    {
        m_lastStatus = MH_ERROR_NOT_CREATED;
        GetHookLogger().Warn("Cannot enable hook: hook was not created");
        return false;
    }

    if (m_enabled)
    {
        m_lastStatus = MH_OK;
        return true;
    }

    m_lastStatus = MH_EnableHook(m_target);

    if (m_lastStatus != MH_OK)
    {
        GetHookLogger().Error(
            "MH_EnableHook failed for target %p: %s",
            m_target,
            StatusToString(m_lastStatus));
        return false;
    }

    m_enabled = true;
    GetHookLogger().Info("Enabled hook: target=%p", m_target);
    return true;
}

bool Hook::Disable()
{
    if (!m_created)
    {
        m_lastStatus = MH_ERROR_NOT_CREATED;
        GetHookLogger().Warn("Cannot disable hook: hook was not created");
        return false;
    }

    if (!m_enabled)
    {
        m_lastStatus = MH_OK;
        return true;
    }

    m_lastStatus = MH_DisableHook(m_target);

    if (m_lastStatus != MH_OK)
    {
        GetHookLogger().Error(
            "MH_DisableHook failed for target %p: %s",
            m_target,
            StatusToString(m_lastStatus));
        return false;
    }

    m_enabled = false;
    GetHookLogger().Info("Disabled hook: target=%p", m_target);
    return true;
}

bool Hook::Remove()
{
    if (!m_created)
    {
        m_lastStatus = MH_OK;
        return true;
    }

    if (m_enabled && !Disable())
        return false;

    m_lastStatus = MH_RemoveHook(m_target);

    if (m_lastStatus != MH_OK)
    {
        GetHookLogger().Error(
            "MH_RemoveHook failed for target %p: %s",
            m_target,
            StatusToString(m_lastStatus));
        return false;
    }

    const void *removedTarget = m_target;
    m_target = nullptr;
    m_detour = nullptr;
    m_original = nullptr;
    m_created = false;
    m_enabled = false;

    s_activeHooks.fetch_sub(1);
    GetHookLogger().Info("Removed hook: target=%p", removedTarget);
    return true;
}
