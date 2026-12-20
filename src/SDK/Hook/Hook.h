
#ifndef HOOK_H
#define HOOK_H

class Hook
{
private:
    void *target;
    void *detour;
    void *original;

    bool created;
    bool enabled;
    int lastStatus;

    static bool initialized;
    static bool ownsInitialization;
    static int initializationStatus;

public:
    Hook();
    ~Hook() = default;

    Hook(const Hook &) = delete;
    Hook &operator=(const Hook &) = delete;

    static bool Initialize();
    static bool Uninitialize();

    bool Create(void *targetAddress, void *detourFunction);
    bool Enable();
    bool Disable();
    bool Remove();

    bool IsCreated() const;
    bool IsEnabled() const;

    void *GetTarget() const;
    void *GetDetour() const;
    void *GetOriginal() const;

    int GetLastStatus() const;

    template <typename T>
    T GetOriginal() const
    {
        return reinterpret_cast<T>(original);
    }
};

#endif
