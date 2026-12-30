#include "SDK/Game/Player/PlayerAvatar.h"

#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Helper/ModuleHelper.h"
#include "SDK/Hook/Hook.h"

#include <atomic>
#include <cmath>
#include <cstring>

namespace
{
    struct CoreGameVariant
    {
        const char *moduleName;
        // RVAs relative to the module image base (0x180000000 in Ghidra)
        std::uintptr_t gameServerBaseRva;
        std::uintptr_t serverLoadingCompleteRva;
        std::uintptr_t singlePlayerAvatarRva; // 0 when the symbol is absent
        std::uintptr_t playerAvatarObjectRva;
        std::uintptr_t transformTypeIdRva;
        std::uintptr_t getComponentByTypeIdGotRva;
        std::uintptr_t teleportRva;
        std::uintptr_t handleTeleportRva;
    };

    // Verified against Ghidra for both runtime variants. Addresses are not
    // uniformly shifted between win10 (DX12) and win7 (DX11), so each one is
    // listed explicitly instead of applying a delta.
    constexpr CoreGameVariant kCoreGameVariants[] = {
        {
            "coregame_rmdwin10_f.dll",
            0x89D798, // coregame::GameHelper::s_pGameServerBase
            0x19BB20, // ServerGameSession::serverLoadingComplete
            0x19BD50, // ServerGameSession::getSinglePlayerAvatarObject
            0x1A28C0, // ServerPlayerController::getAvatarObject
            0x1BD0E0, // TransformComponentState::getTypeIDStatic
            0x5B4CC0, // GOT slot for GameObjectState::getComponentByTypeId
            0x1BE560, // TransformComponentState::teleport
            0x1BDAA0, // TransformComponentState::handleTeleport
        },
        {
            "coregame_rmdwin7_f.dll",
            0x89D7E0, // coregame::GameHelper::s_pGameServerBase
            0x19B900, // ServerGameSession::serverLoadingComplete
            0x0,      // ServerGameSession::getSinglePlayerAvatarObject is absent
            0x1A26A0, // ServerPlayerController::getAvatarObject
            0x1BCEC0, // TransformComponentState::getTypeIDStatic
            0x5B4CA0, // GOT slot for GameObjectState::getComponentByTypeId
            0x1BE340, // TransformComponentState::teleport
            0x1BD880, // TransformComponentState::handleTeleport
        },
    };

    // Confirmed object offsets (shared by both variants)
    constexpr std::uintptr_t kServerBaseSessionOffset = 0xE8;   // GameServerBase + 0xE8 -> ServerGameSession*
    constexpr std::uintptr_t kSessionPlayersOffset = 0x670;     // ServerGameSession + 0x670 -> Player array
    constexpr std::uintptr_t kSessionPlayerCountOffset = 0x678; // ServerGameSession + 0x678 -> player count
    constexpr std::size_t kPlayerEntryStride = 0x78;
    constexpr std::uintptr_t kPlayerEntryControllerOffset = 0x08; // ServerPlayerController*

    // TransformComponentState offsets (shared by both variants)
    constexpr std::uintptr_t kLocalRotationOffset = 0x60;
    constexpr std::uintptr_t kLocalPositionOffset = 0x70;
    constexpr std::uintptr_t kWorldRotationOffset = 0xC0;
    constexpr std::uintptr_t kWorldPositionOffset = 0xD0;

    Hook s_loadingCompleteHook;
    std::atomic<const CoreGameVariant *> s_activeVariant{nullptr};
    std::atomic<void *> s_activeModuleBase{nullptr};
    std::atomic<void *> s_cachedSession{nullptr};
    std::atomic<bool> s_missingModuleLogged{false};

    Logger &GetPlayerLogger()
    {
        static Logger logger("PlayerAvatar");
        return logger;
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

    const CoreGameVariant *FindLoadedVariant()
    {
        for (const CoreGameVariant &variant : kCoreGameVariants)
        {
            if (ModuleHelper::GetModuleBase(variant.moduleName) != nullptr)
                return &variant;
        }
        return nullptr;
    }

    std::uintptr_t ResolveCoreGameAddress(std::uintptr_t rva)
    {
        void *base = s_activeModuleBase.load();
        if (base == nullptr || rva == 0)
        {
            const CoreGameVariant *variant = s_activeVariant.load();
            if (variant == nullptr)
            {
                if (!s_missingModuleLogged.exchange(true))
                {
                    GetPlayerLogger().Warn(
                        "No supported coregame module (rmdwin10/rmdwin7) is loaded; avatar access is unavailable");
                }
            }
            return 0;
        }

        return reinterpret_cast<std::uintptr_t>(base) + rva;
    }

    bool ReadTransformFromComponent(
        void *transformComponent,
        std::uintptr_t rotationOffset,
        std::uintptr_t positionOffset,
        SIMDTransform &outTransform)
    {
        if (transformComponent == nullptr)
            return false;

        const std::uintptr_t base =
            reinterpret_cast<std::uintptr_t>(transformComponent);

        float rotation[4]{};
        float position[4]{};

        if (!ReadValue(base + rotationOffset, rotation))
            return false;

        if (!ReadValue(base + positionOffset, position))
            return false;

        outTransform.qx = rotation[0];
        outTransform.qy = rotation[1];
        outTransform.qz = rotation[2];
        outTransform.qw = rotation[3];

        outTransform.px = position[0];
        outTransform.py = position[1];
        outTransform.pz = position[2];
        outTransform.pw = position[3];

        return true;
    }

    bool IsFiniteTransform(const SIMDTransform &transform)
    {
        return std::isfinite(transform.qx) &&
               std::isfinite(transform.qy) &&
               std::isfinite(transform.qz) &&
               std::isfinite(transform.qw) &&
               std::isfinite(transform.px) &&
               std::isfinite(transform.py) &&
               std::isfinite(transform.pz) &&
               std::isfinite(transform.pw);
    }
}

bool PlayerAvatar::InstallHooks()
{
    if (s_loadingCompleteHook.IsCreated())
        return true;

    Logger &logger = GetPlayerLogger();

    const CoreGameVariant *variant = FindLoadedVariant();
    if (variant == nullptr)
    {
        logger.Error(
            "No supported coregame module (%s or %s) is loaded; player avatar hooks cannot be installed",
            kCoreGameVariants[0].moduleName,
            kCoreGameVariants[1].moduleName);
        return false;
    }

    void *base = ModuleHelper::GetModuleBase(variant->moduleName);
    s_activeVariant.store(variant);
    s_activeModuleBase.store(base);

    void *target = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->serverLoadingCompleteRva));
    if (target == nullptr || !MemoryDumper::IsReadable(target, 1))
    {
        logger.Error(
            "Failed to resolve ServerGameSession::serverLoadingComplete in %s",
            variant->moduleName);
        s_activeVariant.store(nullptr);
        s_activeModuleBase.store(nullptr);
        return false;
    }

    if (!s_loadingCompleteHook.CreateAndEnable(
            target,
            reinterpret_cast<void *>(&PlayerAvatar::Detour_ServerLoadingComplete)))
    {
        logger.Error(
            "Failed to hook ServerGameSession::serverLoadingComplete at %p: %s",
            target,
            s_loadingCompleteHook.GetLastStatusString());
        s_activeVariant.store(nullptr);
        s_activeModuleBase.store(nullptr);
        return false;
    }

    logger.Info(
        "PlayerAvatar hooks installed using %s; serverLoadingComplete hooked at %p",
        variant->moduleName,
        target);
    return true;
}

void PlayerAvatar::RemoveHooks()
{
    s_loadingCompleteHook.Remove();
    s_activeVariant.store(nullptr);
    s_activeModuleBase.store(nullptr);
    s_cachedSession.store(nullptr);
    GetPlayerLogger().Info("PlayerAvatar hooks removed");
}

void* PlayerAvatar::GetServerGameSession()
{
    const CoreGameVariant *variant = s_activeVariant.load();
    if (variant == nullptr)
        return nullptr;

    const std::uintptr_t globalAddress =
        ResolveCoreGameAddress(variant->gameServerBaseRva);

    if (globalAddress != 0)
    {
        void *serverBase = nullptr;
        if (ReadValue(globalAddress, serverBase) && serverBase != nullptr)
        {
            void *session = nullptr;
            const std::uintptr_t sessionSlot =
                reinterpret_cast<std::uintptr_t>(serverBase) +
                kServerBaseSessionOffset;

            if (ReadValue(sessionSlot, session) && session != nullptr)
                return session;
        }
    }

    void *cached = s_cachedSession.load();
    if (cached != nullptr)
        return cached;

    return nullptr;
}

void* PlayerAvatar::GetAvatarEntity()
{
    void *session = GetServerGameSession();
    if (session == nullptr)
        return nullptr;

    const CoreGameVariant *variant = s_activeVariant.load();
    if (variant == nullptr)
        return nullptr;

    void *functionAddress = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->singlePlayerAvatarRva));

    if (functionAddress != nullptr &&
        MemoryDumper::IsReadable(functionAddress, 1))
    {
        using GetSinglePlayerAvatarFn = void *(*)(void *);
        const auto getSinglePlayerAvatar =
            reinterpret_cast<GetSinglePlayerAvatarFn>(functionAddress);

        void *entity = getSinglePlayerAvatar(session);
        if (entity != nullptr)
            return entity;
    }

    // Fallback: iterate the player array and resolve the controller avatar directly
    const std::uintptr_t sessionAddress =
        reinterpret_cast<std::uintptr_t>(session);

    int playerCount = 0;
    if (!ReadValue(sessionAddress + kSessionPlayerCountOffset, playerCount) ||
        playerCount <= 0)
    {
        return nullptr;
    }

    void *players = nullptr;
    if (!ReadValue(sessionAddress + kSessionPlayersOffset, players) ||
        players == nullptr)
    {
        return nullptr;
    }

    void *controllerAvatarAddress = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->playerAvatarObjectRva));

    if (controllerAvatarAddress == nullptr ||
        !MemoryDumper::IsReadable(controllerAvatarAddress, 1))
    {
        return nullptr;
    }

    using GetAvatarObjectFn = void *(*)(void *);
    const auto getAvatarObject =
        reinterpret_cast<GetAvatarObjectFn>(controllerAvatarAddress);

    const std::uintptr_t playersAddress =
        reinterpret_cast<std::uintptr_t>(players);

    for (int index = 0; index < playerCount; ++index)
    {
        const std::uintptr_t entry =
            playersAddress + static_cast<std::uintptr_t>(index) * kPlayerEntryStride;

        void *controller = nullptr;
        if (!ReadValue(entry + kPlayerEntryControllerOffset, controller) ||
            controller == nullptr)
        {
            continue;
        }

        void *entity = getAvatarObject(controller);
        if (entity != nullptr)
            return entity;
    }

    return nullptr;
}

void* PlayerAvatar::GetTransformComponent()
{
    void *entity = GetAvatarEntity();
    if (entity == nullptr)
        return nullptr;

    const CoreGameVariant *variant = s_activeVariant.load();
    if (variant == nullptr)
        return nullptr;

    void *typeIdFunctionAddress = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->transformTypeIdRva));

    if (typeIdFunctionAddress == nullptr ||
        !MemoryDumper::IsReadable(typeIdFunctionAddress, 1))
    {
        return nullptr;
    }

    using GetTypeIdFn = std::uint32_t (*)();
    const auto getTypeId =
        reinterpret_cast<GetTypeIdFn>(typeIdFunctionAddress);

    const std::uint32_t transformTypeId = getTypeId();

    const std::uintptr_t gotSlotAddress =
        ResolveCoreGameAddress(variant->getComponentByTypeIdGotRva);

    if (gotSlotAddress == 0)
        return nullptr;

    void *getComponentFunction = nullptr;
    if (!ReadValue(gotSlotAddress, getComponentFunction) ||
        getComponentFunction == nullptr ||
        !MemoryDumper::IsReadable(getComponentFunction, 1))
    {
        return nullptr;
    }

    using GetComponentByTypeIdFn = void *(*)(void *, std::uint32_t);
    const auto getComponentByTypeId =
        reinterpret_cast<GetComponentByTypeIdFn>(getComponentFunction);

    return getComponentByTypeId(entity, transformTypeId);
}

bool PlayerAvatar::GetWorldTransform(SIMDTransform &outTransform)
{
    void *transform = GetTransformComponent();
    return ReadTransformFromComponent(
        transform,
        kWorldRotationOffset,
        kWorldPositionOffset,
        outTransform);
}

bool PlayerAvatar::GetLocalTransform(SIMDTransform &outTransform)
{
    void *transform = GetTransformComponent();
    return ReadTransformFromComponent(
        transform,
        kLocalRotationOffset,
        kLocalPositionOffset,
        outTransform);
}

bool PlayerAvatar::Teleport(const SIMDTransform &newTransform)
{
    Logger &logger = GetPlayerLogger();

    if (!IsFiniteTransform(newTransform))
    {
        logger.Warn("Teleport rejected: transform contains non-finite values");
        return false;
    }

    void *transform = GetTransformComponent();
    if (transform == nullptr)
    {
        logger.Warn("Teleport failed: transform component is unavailable");
        return false;
    }

    SIMDTransform oldTransform{};
    if (!ReadTransformFromComponent(
            transform,
            kWorldRotationOffset,
            kWorldPositionOffset,
            oldTransform))
    {
        logger.Warn("Teleport failed: unable to read current world transform");
        return false;
    }

    const CoreGameVariant *variant = s_activeVariant.load();
    if (variant == nullptr)
    {
        logger.Error("Teleport failed: no active coregame variant");
        return false;
    }

    void *teleportAddress = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->teleportRva));

    if (teleportAddress == nullptr ||
        !MemoryDumper::IsReadable(teleportAddress, 1))
    {
        logger.Error("Teleport failed: teleport function is unavailable");
        return false;
    }

    using TeleportFn = void (*)(void *, const SIMDTransform *, const SIMDTransform *);
    const auto teleport = reinterpret_cast<TeleportFn>(teleportAddress);

    teleport(transform, &oldTransform, &newTransform);

    logger.Info(
        "Teleport requested: (%.3f, %.3f, %.3f)",
        newTransform.px,
        newTransform.py,
        newTransform.pz);
    return true;
}

bool PlayerAvatar::TeleportTo(float x, float y, float z, float yawDegrees)
{
    Logger &logger = GetPlayerLogger();

    if (!std::isfinite(x) ||
        !std::isfinite(y) ||
        !std::isfinite(z) ||
        !std::isfinite(yawDegrees))
    {
        logger.Warn("TeleportTo rejected: parameters contain non-finite values");
        return false;
    }

    void *transform = GetTransformComponent();
    if (transform == nullptr)
    {
        logger.Warn("TeleportTo failed: transform component is unavailable");
        return false;
    }

    const CoreGameVariant *variant = s_activeVariant.load();
    if (variant == nullptr)
    {
        logger.Error("TeleportTo failed: no active coregame variant");
        return false;
    }

    void *handleTeleportAddress = reinterpret_cast<void *>(
        ResolveCoreGameAddress(variant->handleTeleportRva));

    if (handleTeleportAddress == nullptr ||
        !MemoryDumper::IsReadable(handleTeleportAddress, 1))
    {
        logger.Error("TeleportTo failed: handleTeleport function is unavailable");
        return false;
    }

    using HandleTeleportFn = void (*)(void *, float, float, float, float);
    const auto handleTeleport =
        reinterpret_cast<HandleTeleportFn>(handleTeleportAddress);

    handleTeleport(transform, x, y, z, yawDegrees);

    logger.Info(
        "TeleportTo requested: (%.3f, %.3f, %.3f) yaw=%.3f",
        x,
        y,
        z,
        yawDegrees);
    return true;
}

bool PlayerAvatar::SetPosition(float x, float y, float z)
{
    Logger &logger = GetPlayerLogger();

    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
    {
        logger.Warn("SetPosition rejected: parameters contain non-finite values");
        return false;
    }

    SIMDTransform transform{};
    if (!GetWorldTransform(transform))
    {
        logger.Warn("SetPosition failed: unable to read current world transform");
        return false;
    }

    transform.px = x;
    transform.py = y;
    transform.pz = z;
    transform.pw = 0.0f;

    return Teleport(transform);
}

void PlayerAvatar::Detour_ServerLoadingComplete(void *serverGameSession)
{
    if (serverGameSession != nullptr)
        s_cachedSession.store(serverGameSession);

    using ServerLoadingCompleteFn = void (*)(void *);
    const auto original =
        s_loadingCompleteHook.GetOriginal<ServerLoadingCompleteFn>();

    if (original != nullptr)
    {
        original(serverGameSession);
    }
    else
    {
        GetPlayerLogger().Error(
            "serverLoadingComplete original trampoline is null");
    }
}

// Registration lives with the module itself.
HOOK_REGISTER(PlayerAvatar)
