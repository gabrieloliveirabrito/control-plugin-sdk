#ifndef PLAYER_AVATAR_H
#define PLAYER_AVATAR_H

#include <cstddef>
#include <cstdint>

/**
 * Layout matching coregame::SIMDTransform (32 bytes).
 * Quaternion at offset 0x00, position at offset 0x10.
 * Evidence: CONFIRMED in reverse-engineering/structs/SIMDTransform.md.
 */
struct SIMDTransform
{
    float qx;
    float qy;
    float qz;
    float qw;
    float px;
    float py;
    float pz;
    float pw;
};

static_assert(sizeof(SIMDTransform) == 32, "SIMDTransform must be 32 bytes");
static_assert(offsetof(SIMDTransform, px) == 0x10, "Position must start at offset 0x10");

/**
 * Access to the single-player avatar (Jesse) EntityState and its
 * TransformComponentState through the addresses documented in
 * reverse-engineering/classes/ServerGameSession and TransformComponentState.
 */
class PlayerAvatar
{
private:
    static void Detour_ServerLoadingComplete(void* serverGameSession);

public:
    /** Hook module entry points used by ControlSDK/HOOK_REGISTER. */
    static bool InstallHooks();
    static void RemoveHooks();

    /** Returns the active ServerGameSession* (runtime cache or s_pGameServerBase). */
    static void* GetServerGameSession();

    /** Returns the avatar EntityState* for the local/single player. */
    static void* GetAvatarEntity();

    /** Returns the avatar TransformComponentState* resolved via its type id. */
    static void* GetTransformComponent();

    /** Reads the world transform (quaternion + position) from the avatar. */
    static bool GetWorldTransform(SIMDTransform& outTransform);

    /** Reads the local transform (quaternion + position) from the avatar. */
    static bool GetLocalTransform(SIMDTransform& outTransform);

    /**
     * Moves/rotates the avatar through TransformComponentState::teleport(old, new),
     * preserving the current transform as the previous transform.
     */
    static bool Teleport(const SIMDTransform& newTransform);

    /**
     * Moves the avatar through TransformComponentState::handleTeleport(x, y, z, yaw)
     * so the game builds the yaw quaternion itself.
     */
    static bool TeleportTo(float x, float y, float z, float yawDegrees);

    /** Changes only the world position, preserving the current rotation. */
    static bool SetPosition(float x, float y, float z);
};

#endif // PLAYER_AVATAR_H
