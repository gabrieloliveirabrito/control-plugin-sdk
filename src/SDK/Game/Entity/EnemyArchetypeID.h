#ifndef ENEMY_ARCHETYPE_ID_H
#define ENEMY_ARCHETYPE_ID_H

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>

/**
 * Known NPC/enemy archetype GlobalIDs extracted from the static type-77
 * record table in ep100-000-generic.rmdp (offset 0x2b6fb4df–0x2b86c409).
 *
 * GlobalID formula confirmed: ((id48 & 0xFFFFFFFFFFFF) << 14) | 0x4D
 * All valid entries end with byte 0x4D (verified across all 97 records).
 *
 * These IDs resolve via GlobalIDMap::GetPointer to content::EntityArchetype*
 * instances whose m_strArchetypeName gives the runtime prefab name.
 *
 * Usage example:
 *   // Tag constants are the GlobalIDs directly:
 *   uint64_t gid = EnemyArchetypeID::Tag::GuardBase;  // 0x212B12C103D4404Dlu
 *   auto* archetype = GlobalIDMap::GetPointer(gid);
 *   // or spawn via DynamicEntitySpawner:
 *   // DynamicEntitySpawner::Spawn(EnemyArchetypeID::Tag::GuardBase, transform);
 */
class EnemyArchetypeID
{
public:
    /** @name Enemy archetype tag identifiers
     *  Each tag IS the 64-bit GlobalID from the static catalog.
     *  @{ */
    struct Tag
    {
        static constexpr std::uint64_t GuardBase               = 0x212B12C103D4404Dlu;
        static constexpr std::uint64_t GuardElite              = 0x162012DC0F94404Dlu;
        static constexpr std::uint64_t RangerElite             = 0x1397A85E6D5BC04Dlu;
        static constexpr std::uint64_t RangerBase              = 0x1D7B73E38B49804Dlu;
        static constexpr std::uint64_t RangerUltra             = 0x368CEACBDF8B804Dlu;
        static constexpr std::uint64_t KnightBase              = 0x3C63CDECE110404Dlu;
        static constexpr std::uint64_t AstralFlyer             = 0x21EDC5A49D1B004Dlu;
        static constexpr std::uint64_t TempestBase             = 0x0688AD494400C04Dlu;
        static constexpr std::uint64_t DrifterCharge           = 0x1053E4AD1B06004Dlu;
        static constexpr std::uint64_t DrifterLaunch           = 0x067620C69C0D004Dlu;
        static constexpr std::uint64_t MoldwalkerBase          = 0x3612C99E427AC04Dlu;
        static constexpr std::uint64_t HissMaleAgent           = 0x3C24BB97B029004Dlu;
        static constexpr std::uint64_t HissMaleDefault         = 0x208A3DEC6333C04Dlu;
        static constexpr std::uint64_t HissMaleDefault2        = 0x2EF534C8135B404Dlu;
        static constexpr std::uint64_t HissFemaleDefault       = 0x12655F4B7734004Dlu;
        static constexpr std::uint64_t TurretBulletBase        = 0x046832A904C5004Dlu;
        static constexpr std::uint64_t Master                  = 0x199328B2E366404Dlu;
        static constexpr std::uint64_t EnragedBase             = 0x39B319F763DE004Dlu;
        static constexpr std::uint64_t HissMaleResearch        = 0x0156F61806D8004Dlu;
        static constexpr std::uint64_t HissMale3               = 0x133F440600F2004Dlu;
        static constexpr std::uint64_t HissMaleHatless         = 0x208A3DEC6333C04Dlu;
        static constexpr std::uint64_t HissMaleHatless2        = 0x2EF534C8135B404Dlu;
    };
    /** @} */

    /** @brief Convert a known GlobalID to its archetype path string.
     *  @return The path (e.g. "ag\\enemies\\guard_base"), or empty if not found. */
    static std::string ToPath(std::uint64_t gid);

    /** @brief Check if a GlobalID is a valid known enemy archetype. */
    static bool IsKnown(std::uint64_t gid);

    /** @brief Initialize the static path lookup table.
     *  Must be called once during SDK startup (e.g., from Detour_ServerLoadingComplete). */
    static void Initialize();
};

#endif // ENEMY_ARCHETYPE_ID_H