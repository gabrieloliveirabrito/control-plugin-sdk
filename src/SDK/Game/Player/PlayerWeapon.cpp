#include "SDK/Game/Player/PlayerWeapon.h"

#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Game/CoreGame.h"
#include "SDK/Game/Player/PlayerAvatar.h"

#include <cstring>

namespace
{
    // coregame RVAs (win10 / win7)
    constexpr std::uintptr_t kWeaponStateTypeIdRvaWin10 = 0x1EED20;
    constexpr std::uintptr_t kWeaponStateTypeIdRvaWin7 = 0x1EEA60;

    constexpr std::uintptr_t kInventoryTypeIdRvaWin10 = 0x13D160;
    constexpr std::uintptr_t kInventoryTypeIdRvaWin7 = 0x13CF40;

    constexpr std::uintptr_t kItemTypeIdRvaWin10 = 0x144610;
    constexpr std::uintptr_t kItemTypeIdRvaWin7 = 0x1443F0;

    // Shared object offsets
    constexpr std::uintptr_t kInventoryEquippedItemQueryOffset = 0x40;
    constexpr std::uintptr_t kWeaponStateBalancedDataOffset = 0x38;
    constexpr std::uintptr_t kWeaponStateAmmoInClipOffset = 0x110;
    constexpr std::uintptr_t kWeaponStateAimTargetPinOffset = 0x60;

    constexpr std::uintptr_t kBalancedDataAmmoCapacityOffset = 0x10;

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

    void *ResolveWeaponStateOnOwner(void *owner)
    {
        if (owner == nullptr)
            return nullptr;

        std::uint32_t weaponStateTypeId = 0;
        if (!CoreGame::CallGetTypeIdStatic(
                kWeaponStateTypeIdRvaWin10,
                kWeaponStateTypeIdRvaWin7,
                weaponStateTypeId))
        {
            return nullptr;
        }

        return CoreGame::GetComponentByTypeId(owner, weaponStateTypeId);
    }
}

void *PlayerWeapon::GetInventoryComponentState()
{
    void *avatar = PlayerAvatar::GetAvatarEntity();
    if (avatar == nullptr)
        return nullptr;

    std::uint32_t inventoryTypeId = 0;
    if (!CoreGame::CallGetTypeIdStatic(
            kInventoryTypeIdRvaWin10,
            kInventoryTypeIdRvaWin7,
            inventoryTypeId))
    {
        return nullptr;
    }

    return CoreGame::GetComponentByTypeId(avatar, inventoryTypeId);
}

void *PlayerWeapon::GetEquippedItemComponentState()
{
    void *inventory = GetInventoryComponentState();
    if (inventory == nullptr)
        return nullptr;

    const std::uintptr_t inventoryAddress =
        reinterpret_cast<std::uintptr_t>(inventory);

    std::uint64_t itemGlobalId = 0;
    std::uint32_t itemTypeId = 0;

    if (!ReadValue(
            inventoryAddress + kInventoryEquippedItemQueryOffset,
            itemGlobalId) ||
        !ReadValue(
            inventoryAddress + kInventoryEquippedItemQueryOffset + 8,
            itemTypeId))
    {
        return nullptr;
    }

    if (itemGlobalId == 0)
        return nullptr;

    if (itemTypeId == 0)
    {
        CoreGame::CallGetTypeIdStatic(
            kItemTypeIdRvaWin10,
            kItemTypeIdRvaWin7,
            itemTypeId);
    }

    if (itemTypeId == 0)
        return nullptr;

    return CoreGame::ResolveComponentStateFromGlobalId(
        itemGlobalId,
        itemTypeId);
}

void *PlayerWeapon::GetWeaponComponentState()
{
    void *avatar = PlayerAvatar::GetAvatarEntity();
    if (avatar == nullptr)
        return nullptr;

    // Preferred path: the weapon component is attached directly to the avatar.
    void *weaponState = ResolveWeaponStateOnOwner(avatar);
    if (weaponState != nullptr)
        return weaponState;

    // Fallback: equipped item entity referenced by the avatar inventory.
    void *itemState = GetEquippedItemComponentState();
    if (itemState == nullptr)
        return nullptr;

    void *itemOwner = CoreGame::GetOwnerGameObjectState(itemState);
    if (itemOwner == nullptr)
        return nullptr;

    return ResolveWeaponStateOnOwner(itemOwner);
}

bool PlayerWeapon::GetAmmo(int &outAmmoInClip, int &outAmmoCapacity)
{
    outAmmoInClip = -1;
    outAmmoCapacity = -1;

    try
    {
        void *weaponState = GetWeaponComponentState();
        if (weaponState == nullptr)
            return false;

        const std::uintptr_t weaponAddress =
            reinterpret_cast<std::uintptr_t>(weaponState);

        int ammoInClip = 0;
        if (!ReadValue(
                weaponAddress + kWeaponStateAmmoInClipOffset,
                ammoInClip))
        {
            return false;
        }

        std::uintptr_t balancedData = 0;
        if (!ReadValue(
                weaponAddress + kWeaponStateBalancedDataOffset,
                balancedData) ||
            balancedData == 0)
        {
            return false;
        }

        int ammoCapacity = 0;
        if (!ReadValue(
                balancedData + kBalancedDataAmmoCapacityOffset,
                ammoCapacity))
        {
            return false;
        }

        outAmmoInClip = ammoInClip;
        outAmmoCapacity = ammoCapacity;
        return true;
    }
    catch (...)
    {
        outAmmoInClip = -1;
        outAmmoCapacity = -1;
        return false;
    }
}

int PlayerWeapon::GetAmmoInClip()
{
    int ammoInClip = -1;
    int ammoCapacity = -1;
    if (!GetAmmo(ammoInClip, ammoCapacity))
        return -1;
    return ammoInClip;
}

int PlayerWeapon::GetAmmoCapacity()
{
    int ammoInClip = -1;
    int ammoCapacity = -1;
    if (!GetAmmo(ammoInClip, ammoCapacity))
        return -1;
    return ammoCapacity;
}

bool PlayerWeapon::HasAmmo()
{
    int ammoInClip = -1;
    int ammoCapacity = -1;
    if (!GetAmmo(ammoInClip, ammoCapacity))
        return false;

    return ammoInClip > 0 || ammoCapacity == -1;
}

bool PlayerWeapon::GetAimTarget(float &outX, float &outY, float &outZ)
{
    outX = 0.0f;
    outY = 0.0f;
    outZ = 0.0f;

    try
    {
        void *weaponState = GetWeaponComponentState();
        if (weaponState == nullptr)
            return false;

        const std::uintptr_t weaponAddress =
            reinterpret_cast<std::uintptr_t>(weaponState);

        std::uintptr_t valuePointer = 0;
        if (!ReadValue(
                weaponAddress + kWeaponStateAimTargetPinOffset,
                valuePointer) ||
            valuePointer == 0)
        {
            return false;
        }

        float values[3]{};
        if (!ReadValue(valuePointer, values))
            return false;

        outX = values[0];
        outY = values[1];
        outZ = values[2];
        return true;
    }
    catch (...)
    {
        outX = 0.0f;
        outY = 0.0f;
        outZ = 0.0f;
        return false;
    }
}
