#ifndef HOOK_H
#define HOOK_H

#include <MinHook.h>

/**
 * RAII wrapper around a single MinHook target/detour pair.
 *
 * Each Hook instance owns one target function. Multiple instances can be used
 * simultaneously to hook multiple functions. The MinHook library itself is
 * initialized once through the static Initialize/Uninitialize methods.
 */
class Hook
{
private:
    void* m_target;
    void* m_detour;
    void* m_original;

    bool m_created;
    bool m_enabled;
    MH_STATUS m_lastStatus;

    static bool s_initialized;
    static bool s_ownsInitialization;
    static MH_STATUS s_initializationStatus;

public:
    Hook();
    ~Hook();

    // Delete copy/move semantics
    Hook(const Hook &) = delete;
    Hook &operator=(const Hook &) = delete;
    Hook(Hook &&) = delete;
    Hook &operator=(Hook &&) = delete;

    // MinHook global lifecycle management
    static bool Initialize();
    static bool Uninitialize();
    static bool IsInitialized();
    static MH_STATUS GetInitializationStatus();

    // Backwards-compatible singleton accessor. Not required for multi-hook use.
    static Hook &GetInstance();

    // Translates a MinHook status code to a readable string
    static const char *StatusToString(MH_STATUS status);

    // Core hook management functions
    bool Create(void *targetAddress, void *detourFunction);
    bool CreateAndEnable(void *targetAddress, void *detourFunction);
    bool Enable();
    bool Disable();
    bool Remove();

    // Accessors
    bool IsCreated() const { return m_created; }
    bool IsEnabled() const { return m_enabled; }

    // Getters for addresses
    void* GetTarget() const { return m_target; }
    void* GetDetour() const { return m_detour; }
    void* GetOriginal() const { return m_original; }

    // Status getter
    MH_STATUS GetLastStatus() const { return m_lastStatus; }
    const char *GetLastStatusString() const { return StatusToString(m_lastStatus); }

    template <typename T>
    T GetOriginal() const
    {
        return reinterpret_cast<T>(m_original);
    }
};

#endif // HOOK_H
