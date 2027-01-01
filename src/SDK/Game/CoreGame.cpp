#include "SDK/Game/CoreGame.h"

#include "SDK/Core/Logger.h"
#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Helper/ModuleHelper.h"

#include <atomic>
#include <cstring>

namespace
{
    struct CoreGameVariantInfo
    {
        CoreGame::Variant variant;
        const char *moduleName;
        std::uintptr_t getComponentByTypeIdGotRva;
        std::uintptr_t resolveComponentFromGlobalIdRva;
    };

    // GOT slot for r::GameObjectState::getComponentByTypeId and the
    // {GlobalID, typeId} -> ComponentStateBase* helper.
    constexpr CoreGameVariantInfo kVariants[] = {
        {
            CoreGame::Variant::Win10,
            "coregame_rmdwin10_f.dll",
            0x5B4CC0, // GOT slot for GameObjectState::getComponentByTypeId
            0x0F0A30, // FUN_1800f0a30 (GlobalID + typeId -> ComponentStateBase*)
        },
        {
            CoreGame::Variant::Win7,
            "coregame_rmdwin7_f.dll",
            0x5B4CA0, // GOT slot for GameObjectState::getComponentByTypeId
            0x0F0810, // FUN_1800f0810 (GlobalID + typeId -> ComponentStateBase*)
        },
    };

    constexpr std::uintptr_t kComponentStateOwnerOffset = 0x28;

    const CoreGameVariantInfo *FindLoadedVariant()
    {
        for (const CoreGameVariantInfo &info : kVariants)
        {
            if (ModuleHelper::GetModuleBase(info.moduleName) != nullptr)
                return &info;
        }
        return nullptr;
    }

    Logger &GetLogger()
    {
        static Logger logger("CoreGame");
        return logger;
    }

    std::atomic<bool> s_variantLogged{false};
    std::atomic<CoreGame::Variant> s_loggedVariant{CoreGame::Variant::Unknown};

    void LogVariantOnce(const CoreGameVariantInfo *info)
    {
        if (info == nullptr)
            return;

        if (s_loggedVariant.exchange(info->variant) != info->variant)
        {
            s_variantLogged.store(true);
            GetLogger().Info(
                "Using coregame variant %s",
                info->moduleName);
        }
    }

    template <typename T>
    bool ReadValue(std::uintptr_t address, T &outValue)
    {
        if (address == 0)
            return false;

        const void *pointer = reinterpret_cast<const void *>(address);
        if (!MemoryDumper::IsReadable(pointer, sizeof(T)))
            return false;

        std::memcpy(&outValue, pointer, sizeof(T));
        return true;
    }

    template <typename Function>
    bool CallReadableFunction(void *address, Function &outFunction)
    {
        if (address == nullptr || !MemoryDumper::IsReadable(address, 1))
            return false;

        outFunction = reinterpret_cast<Function>(address);
        return true;
    }
}

CoreGame::Variant CoreGame::GetVariant()
{
    const CoreGameVariantInfo *info = FindLoadedVariant();
    if (info == nullptr)
        return Variant::Unknown;

    LogVariantOnce(info);
    return info->variant;
}

void *CoreGame::GetModuleBase()
{
    const CoreGameVariantInfo *info = FindLoadedVariant();
    if (info == nullptr)
        return nullptr;

    LogVariantOnce(info);
    return ModuleHelper::GetModuleBase(info->moduleName);
}

void *CoreGame::ResolveRva(
    std::uintptr_t win10Rva,
    std::uintptr_t win7Rva)
{
    const CoreGameVariantInfo *info = FindLoadedVariant();
    if (info == nullptr)
        return nullptr;

    const std::uintptr_t rva =
        info->variant == Variant::Win10 ? win10Rva : win7Rva;
    if (rva == 0)
        return nullptr;

    void *base = ModuleHelper::GetModuleBase(info->moduleName);
    if (base == nullptr)
        return nullptr;

    return reinterpret_cast<void *>(
        reinterpret_cast<std::uintptr_t>(base) + rva);
}

bool CoreGame::CallGetTypeIdStatic(
    std::uintptr_t win10Rva,
    std::uintptr_t win7Rva,
    std::uint32_t &outTypeId)
{
    outTypeId = 0;

    try
    {
        void *address = ResolveRva(win10Rva, win7Rva);
        using GetTypeIdFn = std::uint32_t (*)();
        GetTypeIdFn getTypeId = nullptr;
        if (!CallReadableFunction(address, getTypeId))
            return false;

        outTypeId = getTypeId();
        return outTypeId != 0;
    }
    catch (...)
    {
        outTypeId = 0;
        return false;
    }
}

void *CoreGame::GetComponentByTypeId(
    void *gameObjectState,
    std::uint32_t typeId)
{
    if (gameObjectState == nullptr || typeId == 0)
        return nullptr;

    const CoreGameVariantInfo *info = FindLoadedVariant();
    if (info == nullptr)
        return nullptr;

    void *base = ModuleHelper::GetModuleBase(info->moduleName);
    if (base == nullptr)
        return nullptr;

    const std::uintptr_t gotSlotAddress =
        reinterpret_cast<std::uintptr_t>(base) +
        info->getComponentByTypeIdGotRva;

    void *getComponentFunction = nullptr;
    if (!ReadValue(gotSlotAddress, getComponentFunction) ||
        getComponentFunction == nullptr)
    {
        return nullptr;
    }

    using GetComponentFn = void *(*)(void *, std::uint32_t);
    GetComponentFn getComponent = nullptr;
    if (!CallReadableFunction(getComponentFunction, getComponent))
        return nullptr;

    try
    {
        return getComponent(gameObjectState, typeId);
    }
    catch (...)
    {
        return nullptr;
    }
}

void *CoreGame::ResolveComponentStateFromGlobalId(
    std::uint64_t globalId,
    std::uint32_t typeId)
{
    if (globalId == 0 || typeId == 0)
        return nullptr;

    const CoreGameVariantInfo *info = FindLoadedVariant();
    if (info == nullptr)
        return nullptr;

    void *base = ModuleHelper::GetModuleBase(info->moduleName);
    if (base == nullptr)
        return nullptr;

    void *helperAddress = reinterpret_cast<void *>(
        reinterpret_cast<std::uintptr_t>(base) +
        info->resolveComponentFromGlobalIdRva);

    using ResolveFn = void *(*)(void *);
    ResolveFn resolve = nullptr;
    if (!CallReadableFunction(helperAddress, resolve))
        return nullptr;

    GlobalIdTypeQuery query{};
    query.globalId = globalId;
    query.typeId = typeId;
    query.reserved = 0;

    try
    {
        return resolve(&query);
    }
    catch (...)
    {
        return nullptr;
    }
}

void *CoreGame::GetOwnerGameObjectState(void *componentState)
{
    if (componentState == nullptr)
        return nullptr;

    void *owner = nullptr;
    const std::uintptr_t address =
        reinterpret_cast<std::uintptr_t>(componentState) +
        kComponentStateOwnerOffset;

    if (!ReadValue(address, owner))
        return nullptr;

    return owner;
}
