#ifndef NPC_MANAGER_H
#define NPC_MANAGER_H

#include <cstdint>
#include <string>
#include <vector>

/**
 * Read-only snapshot of bonsai::NPCManager state for the local player.
 *
 * Access path (CONFIRMED statically in bonsai win10/win7):
 *   BonsaiManager::sm_pInstance (RVA 0x6403b0 win10 / 0x640360 win7)
 *     -> BonsaiManager+0x48 : NPCManager*
 *     -> NPCManager+0xe0    : snapshot NPCData* vector data
 *     -> NPCManager+0xe8    : snapshot count
 *     NPCData stride 0x90:
 *       +0x00 r::GlobalID (NPC entity id)
 *       +0x30 aimPosition Vector3
 *       +0x64 isAiming
 *       +0x70 playerAimingAtAI
 *       +0x71 playerShootingAtAI
 *
 * Archetype name resolution (CONFIRMED statically):
 *   NPC GlobalID + TransformComponentState type id
 *     -> FUN_1800f0a30 / FUN_1800f0810 -> TransformComponentState*
 *     -> owner GameObjectState* at +0x28
 *     -> EntityState+0x80 archetype GlobalID -> GlobalIDMap -> EntityArchetype
 *     -> m_strArchetypeName.
 */
struct NPCDataSnapshot
{
    std::uint64_t globalId = 0;
    float aimPositionX = 0.0f;
    float aimPositionY = 0.0f;
    float aimPositionZ = 0.0f;
    bool isAiming = false;
    bool playerAimingAtAI = false;
    bool playerShootingAtAI = false;
};

class NPCManager
{
public:
    /** True when the bonsai module and the NPCManager instance are reachable. */
    static bool IsAvailable();

    /** Returns the live bonsai::NPCManager* or nullptr. */
    static void *GetInstance();

    /** Copies every NPC record from the manager's snapshot vector. */
    static bool GetSnapshot(std::vector<NPCDataSnapshot> &outNPCs);

    /** Copies only NPCs whose playerAimingAtAI flag is set. */
    static bool GetAimedNPCs(std::vector<NPCDataSnapshot> &outNPCs);

    /** Copies only NPCs whose playerShootingAtAI flag is set. */
    static bool GetShotNPCs(std::vector<NPCDataSnapshot> &outNPCs);

    /**
     * Returns the NPC currently aimed at by the player. Prefers an NPC that is
     * both aimed and shot at, then the first aimed NPC, then the first shot NPC.
     */
    static bool GetCurrentAimedNPC(NPCDataSnapshot &outNPC);

    /**
     * Resolves an NPC entity GlobalID to its content::EntityArchetype name.
     */
    static bool GetArchetypeName(
        std::uint64_t npcGlobalId,
        std::string &outArchetypeName);

    /**
     * Convenience helper returning the current aimed enemy's archetype name.
     * Returns true when an aimed NPC exists; outArchetypeName is filled when
     * archetype resolution succeeds.
     */
    static bool GetCurrentAimedEnemy(
        std::string &outArchetypeName,
        NPCDataSnapshot *outNPC = nullptr);
};

#endif // NPC_MANAGER_H
