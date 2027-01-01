#include "SDK/Game/AI/NPCManager.h"

#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Game/CoreGame.h"
#include "SDK/Game/Entity/EntityArchetype.h"
#include "SDK/Helper/ModuleHelper.h"

#include <cstring>

namespace
{
    struct BonsaiVariant
    {
        const char *moduleName;
        std::uintptr_t bonsaiManagerInstanceRva;
    };

    // Confirmed via Ghidra for both runtime variants.
    constexpr BonsaiVariant kBonsaiVariants[] = {
        {
            "bonsai_rmdwin10_f.dll",
            0x6403B0, // bonsai::BonsaiManager::sm_pInstance
        },
        {
            "bonsai_rmdwin7_f.dll",
            0x640360, // bonsai::BonsaiManager::sm_pInstance
        },
    };

    // Shared offsets
    constexpr std::uintptr_t kBonsaiManagerNpcManagerOffset = 0x48;
    constexpr std::uintptr_t kNpcManagerSnapshotDataOffset = 0xE0;
    constexpr std::uintptr_t kNpcManagerSnapshotCountOffset = 0xE8;
    constexpr std::uintptr_t kNpcManagerSnapshotCapacityOffset = 0xEC;

    constexpr std::size_t kNpcDataStride = 0x90;
    constexpr std::uintptr_t kNpcDataGlobalIdOffset = 0x00;
    constexpr std::uintptr_t kNpcDataAimPositionOffset = 0x30;
    constexpr std::uintptr_t kNpcDataIsAimingOffset = 0x64;
    constexpr std::uintptr_t kNpcDataPlayerAimingOffset = 0x70;
    constexpr std::uintptr_t kNpcDataPlayerShootingOffset = 0x71;
    constexpr std::uint32_t kSnapshotCapacityMask = 0x3FFFFFFFu;
    constexpr std::uint32_t kMaxNpcCount = 65536;

    // coregame TransformComponentState::getTypeIDStatic RVAs
    constexpr std::uintptr_t kTransformTypeIdRvaWin10 = 0x1BD0E0;
    constexpr std::uintptr_t kTransformTypeIdRvaWin7 = 0x1BCEC0;

    const BonsaiVariant *FindLoadedBonsaiVariant()
    {
        for (const BonsaiVariant &variant : kBonsaiVariants)
        {
            if (ModuleHelper::GetModuleBase(variant.moduleName) != nullptr)
                return &variant;
        }
        return nullptr;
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
}

bool NPCManager::IsAvailable()
{
    return GetInstance() != nullptr;
}

void *NPCManager::GetInstance()
{
    const BonsaiVariant *variant = FindLoadedBonsaiVariant();
    if (variant == nullptr)
        return nullptr;

    void *base = ModuleHelper::GetModuleBase(variant->moduleName);
    if (base == nullptr)
        return nullptr;

    const std::uintptr_t instanceSlot =
        reinterpret_cast<std::uintptr_t>(base) +
        variant->bonsaiManagerInstanceRva;

    void *bonsaiManager = nullptr;
    if (!ReadValue(instanceSlot, bonsaiManager) ||
        bonsaiManager == nullptr)
    {
        return nullptr;
    }

    void *npcManager = nullptr;
    const std::uintptr_t npcManagerSlot =
        reinterpret_cast<std::uintptr_t>(bonsaiManager) +
        kBonsaiManagerNpcManagerOffset;

    if (!ReadValue(npcManagerSlot, npcManager))
        return nullptr;

    return npcManager;
}

bool NPCManager::GetSnapshot(std::vector<NPCDataSnapshot> &outNPCs)
{
    outNPCs.clear();

    try
    {
        void *manager = GetInstance();
        if (manager == nullptr)
            return false;

        const std::uintptr_t managerAddress =
            reinterpret_cast<std::uintptr_t>(manager);

        std::uintptr_t dataPointer = 0;
        std::uint32_t count = 0;
        std::uint32_t capacityField = 0;

        if (!ReadValue(
                managerAddress + kNpcManagerSnapshotDataOffset,
                dataPointer) ||
            !ReadValue(
                managerAddress + kNpcManagerSnapshotCountOffset,
                count) ||
            !ReadValue(
                managerAddress + kNpcManagerSnapshotCapacityOffset,
                capacityField))
        {
            return false;
        }

        if (count == 0)
            return true;

        if (dataPointer == 0 || count > kMaxNpcCount)
            return false;

        const std::uint32_t capacity =
            capacityField & kSnapshotCapacityMask;
        if (capacity != 0 && count > capacity)
            return false;

        const std::size_t totalBytes =
            static_cast<std::size_t>(count) * kNpcDataStride;
        const void *data =
            reinterpret_cast<const void *>(dataPointer);

        if (!MemoryDumper::IsReadable(data, totalBytes))
            return false;

        outNPCs.reserve(count);

        for (std::uint32_t index = 0; index < count; ++index)
        {
            const std::uintptr_t entryAddress =
                dataPointer +
                static_cast<std::uintptr_t>(index) * kNpcDataStride;

            NPCDataSnapshot snapshot{};
            if (!ReadValue(
                    entryAddress + kNpcDataGlobalIdOffset,
                    snapshot.globalId))
            {
                continue;
            }

            float aimPosition[3]{};
            if (ReadValue(
                    entryAddress + kNpcDataAimPositionOffset,
                    aimPosition))
            {
                snapshot.aimPositionX = aimPosition[0];
                snapshot.aimPositionY = aimPosition[1];
                snapshot.aimPositionZ = aimPosition[2];
            }

            ReadValue(
                entryAddress + kNpcDataIsAimingOffset,
                snapshot.isAiming);
            ReadValue(
                entryAddress + kNpcDataPlayerAimingOffset,
                snapshot.playerAimingAtAI);
            ReadValue(
                entryAddress + kNpcDataPlayerShootingOffset,
                snapshot.playerShootingAtAI);

            outNPCs.push_back(snapshot);
        }

        return true;
    }
    catch (...)
    {
        outNPCs.clear();
        return false;
    }
}

bool NPCManager::GetAimedNPCs(std::vector<NPCDataSnapshot> &outNPCs)
{
    outNPCs.clear();

    std::vector<NPCDataSnapshot> all;
    if (!GetSnapshot(all))
        return false;

    try
    {
        outNPCs.reserve(all.size());
        for (const NPCDataSnapshot &npc : all)
        {
            if (npc.playerAimingAtAI)
                outNPCs.push_back(npc);
        }
        return true;
    }
    catch (...)
    {
        outNPCs.clear();
        return false;
    }
}

bool NPCManager::GetShotNPCs(std::vector<NPCDataSnapshot> &outNPCs)
{
    outNPCs.clear();

    std::vector<NPCDataSnapshot> all;
    if (!GetSnapshot(all))
        return false;

    try
    {
        outNPCs.reserve(all.size());
        for (const NPCDataSnapshot &npc : all)
        {
            if (npc.playerShootingAtAI)
                outNPCs.push_back(npc);
        }
        return true;
    }
    catch (...)
    {
        outNPCs.clear();
        return false;
    }
}

bool NPCManager::GetCurrentAimedNPC(NPCDataSnapshot &outNPC)
{
    outNPC = NPCDataSnapshot{};

    std::vector<NPCDataSnapshot> all;
    if (!GetSnapshot(all))
        return false;

    bool foundAiming = false;
    NPCDataSnapshot firstAiming{};
    bool foundShooting = false;
    NPCDataSnapshot firstShooting{};

    for (const NPCDataSnapshot &npc : all)
    {
        if (npc.playerAimingAtAI && npc.playerShootingAtAI)
        {
            outNPC = npc;
            return true;
        }

        if (npc.playerAimingAtAI && !foundAiming)
        {
            firstAiming = npc;
            foundAiming = true;
        }

        if (npc.playerShootingAtAI && !foundShooting)
        {
            firstShooting = npc;
            foundShooting = true;
        }
    }

    if (foundAiming)
    {
        outNPC = firstAiming;
        return true;
    }

    if (foundShooting)
    {
        outNPC = firstShooting;
        return true;
    }

    return false;
}

bool NPCManager::GetArchetypeName(
    std::uint64_t npcGlobalId,
    std::string &outArchetypeName)
{
    outArchetypeName.clear();

    try
    {
        if (npcGlobalId == 0)
            return false;

        std::uint32_t transformTypeId = 0;
        if (!CoreGame::CallGetTypeIdStatic(
                kTransformTypeIdRvaWin10,
                kTransformTypeIdRvaWin7,
                transformTypeId))
        {
            return false;
        }

        void *transformState =
            CoreGame::ResolveComponentStateFromGlobalId(
                npcGlobalId,
                transformTypeId);
        if (transformState == nullptr)
            return false;

        void *owner = CoreGame::GetOwnerGameObjectState(transformState);
        if (owner == nullptr)
            return false;

        return EntityArchetype::GetArchetypeName(owner, outArchetypeName);
    }
    catch (...)
    {
        outArchetypeName.clear();
        return false;
    }
}

bool NPCManager::GetCurrentAimedEnemy(
    std::string &outArchetypeName,
    NPCDataSnapshot *outNPC)
{
    outArchetypeName.clear();
    if (outNPC != nullptr)
        *outNPC = NPCDataSnapshot{};

    NPCDataSnapshot current{};
    if (!GetCurrentAimedNPC(current))
        return false;

    if (outNPC != nullptr)
        *outNPC = current;

    GetArchetypeName(current.globalId, outArchetypeName);
    return true;
}
