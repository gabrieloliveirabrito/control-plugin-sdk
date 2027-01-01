#ifndef PLAYER_WEAPON_H
#define PLAYER_WEAPON_H

#include <cstdint>

/**
 * Access to the local player's equipped coregame::WeaponComponentState.
 *
 * Resolution path (CONFIRMED statically in coregame win10/win7):
 *   PlayerAvatar entity
 *     -> getComponentByTypeId(avatar, WeaponComponentState::getTypeIDStatic())
 *     -> or getComponentByTypeId(avatar, InventoryComponentState::getTypeIDStatic())
 *        -> equipped item query at InventoryComponentState+0x40
 *           ({GlobalID at +0x40, typeId at +0x48})
 *        -> FUN_1800f0a30 / FUN_1800f0810 (GlobalID+typeId -> ItemComponentState*)
 *        -> owner GameObjectState* at ItemComponentState+0x28
 *        -> getComponentByTypeId(owner, WeaponComponentState::getTypeIDStatic())
 *
 * Ammo fields (CONFIRMED in win10 and win7):
 *   WeaponComponentState+0x110 : int ammoInClip
 *   WeaponComponentState+0x38  : balanced data pointer
 *   balancedData+0x10          : int ammoCapacity
 *
 * Aim target (INFERRED from flow-pin usage in win10/win7):
 *   WeaponComponentState+0x60  : pointer to the m_in_vAimTarget Vector3 value.
 */
class PlayerWeapon
{
public:
    /** Returns the player's WeaponComponentState*, or nullptr if unavailable. */
    static void *GetWeaponComponentState();

    /** Returns the player's InventoryComponentState* from the avatar, if any. */
    static void *GetInventoryComponentState();

    /** Returns the equipped ItemComponentState*, or nullptr if unavailable. */
    static void *GetEquippedItemComponentState();

    /** Reads ammo in clip and ammo capacity from the equipped weapon. */
    static bool GetAmmo(int &outAmmoInClip, int &outAmmoCapacity);

    /** Reads only the current ammo in the clip. Returns -1 on failure. */
    static int GetAmmoInClip();

    /** Reads only the ammo capacity. Returns -1 on failure. */
    static int GetAmmoCapacity();

    /**
     * True when the weapon has ammo available (clip > 0 or capacity == -1,
     * the sentinel for non-consuming ammo observed in updateShooting).
     */
    static bool HasAmmo();

    /**
     * Reads the weapon's m_in_vAimTarget point (world-space Vector3).
     * This is the aim target point fed to the weapon flow graph; it is not
     * necessarily an entity identity.
     */
    static bool GetAimTarget(float &outX, float &outY, float &outZ);
};

#endif // PLAYER_WEAPON_H
