
#include <SDK/Hook/Hook.h>

#include <MinHook.h>

Hook::Hook()
    : target(nullptr),
      detour(nullptr),
      original(nullptr),
      created(false),
      enabled(false),
      lastStatus(MH_OK)
{
}

bool Hook::initialized = false;
bool Hook::ownsInitialization = false;
int Hook::initializationStatus = MH_OK;

bool Hook::Initialize()
{
    if (initialized)
        return true;

    initializationStatus = MH_Initialize();

    if (initializationStatus == MH_OK)
    {
        initialized = true;
        ownsInitialization = true;
        return true;
    }

    if (initializationStatus == MH_ERROR_ALREADY_INITIALIZED)
    {
        initialized = true;
        ownsInitialization = false;
        return true;
    }

    return false;
}

bool Hook::Uninitialize()
{
    if (!initialized)
        return true;

    // Não encerra uma instância inicializada por outro componente.
    if (!ownsInitialization)
        return true;

    const MH_STATUS status = MH_Uninitialize();

    if (status != MH_OK)
        return false;

    initialized = false;
    ownsInitialization = false;

    return true;
}

bool Hook::Create(void *targetAddress, void *detourFunction)
{
    if (created || !targetAddress || !detourFunction)
        return false;

    if (!Initialize())
        return false;

    target = targetAddress;
    detour = detourFunction;

    lastStatus = MH_CreateHook(
        target,
        detour,
        &original);

    if (lastStatus != MH_OK)
    {
        target = nullptr;
        detour = nullptr;
        original = nullptr;
        return false;
    }

    created = true;
    return true;
}

bool Hook::Enable()
{
    if (!created || enabled)
        return false;

    lastStatus = MH_EnableHook(target);

    if (lastStatus != MH_OK)
        return false;

    enabled = true;
    return true;
}

bool Hook::Disable()
{
    if (!created || !enabled)
        return false;

    lastStatus = MH_DisableHook(target);

    if (lastStatus != MH_OK)
        return false;

    enabled = false;
    return true;
}

bool Hook::Remove()
{
    if (!created)
        return false;

    if (enabled && !Disable())
        return false;

    lastStatus = MH_RemoveHook(target);

    if (lastStatus != MH_OK)
        return false;

    target = nullptr;
    detour = nullptr;
    original = nullptr;

    created = false;
    enabled = false;

    return true;
}

bool Hook::IsCreated() const
{
    return created;
}

bool Hook::IsEnabled() const
{
    return enabled;
}

void *Hook::GetTarget() const
{
    return target;
}

void *Hook::GetDetour() const
{
    return detour;
}

void *Hook::GetOriginal() const
{
    return original;
}

int Hook::GetLastStatus() const
{
    return lastStatus;
}
