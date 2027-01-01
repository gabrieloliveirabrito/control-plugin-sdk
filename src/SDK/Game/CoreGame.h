#ifndef CORE_GAME_H
#define CORE_GAME_H

#include <cstdint>

/**
 * Shared access to the loaded coregame module (win10 / win7 runtime variants).
 *
 * Provides variant-aware RVA resolution and the two engine helpers needed by
 * the gameplay wrappers:
 *   - r::GameObjectState::getComponentByTypeId (through its GOT slot)
 *   - FUN_1800f0a30 / FUN_1800f0810, which resolves a {GlobalID, typeId}
 *     query to a ComponentStateBase* via GlobalIDMap and the entity table.
 */
class CoreGame
{
public:
    enum class Variant
    {
        Unknown = 0,
        Win10,
        Win7,
    };

    /** Runtime layout descriptor for a {GlobalID, componentTypeId} query. */
    struct GlobalIdTypeQuery
    {
        std::uint64_t globalId;
        std::uint32_t typeId;
        std::uint32_t reserved;
    };

    /** Returns the detected coregame runtime variant. */
    static Variant GetVariant();

    /** Returns the base address of the detected coregame module. */
    static void *GetModuleBase();

    /**
     * Resolves an RVA using the detected variant.
     * Returns nullptr when the module is unavailable or both RVAs are zero.
     */
    static void *ResolveRva(
        std::uintptr_t win10Rva,
        std::uintptr_t win7Rva);

    /** Calls a static getTypeIDStatic function for the active variant. */
    static bool CallGetTypeIdStatic(
        std::uintptr_t win10Rva,
        std::uintptr_t win7Rva,
        std::uint32_t &outTypeId);

    /** Calls r::GameObjectState::getComponentByTypeId(state, typeId). */
    static void *GetComponentByTypeId(
        void *gameObjectState,
        std::uint32_t typeId);

    /**
     * Resolves a GlobalID + component type id to a ComponentStateBase*.
     * Uses FUN_1800f0a30 (win10) / FUN_1800f0810 (win7).
     */
    static void *ResolveComponentStateFromGlobalId(
        std::uint64_t globalId,
        std::uint32_t typeId);

    /**
     * Reads the owning GameObjectState* stored at ComponentStateBase+0x28.
     * CONFIRMED via callers that pass the result to getComponentByTypeId.
     */
    static void *GetOwnerGameObjectState(void *componentState);
};

#endif // CORE_GAME_H
