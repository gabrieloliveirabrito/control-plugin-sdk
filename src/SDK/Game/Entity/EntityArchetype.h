#ifndef ENTITY_ARCHETYPE_H
#define ENTITY_ARCHETYPE_H

#include <cstddef>
#include <cstdint>
#include <string>

/**
 * Read-only helpers for resolving an entity's archetype/prefab name.
 *
 * Path (confirmed via static analysis of coregame_rmdwin10_f.dll and
 * rl_rmdwin10_f.dll):
 *   EntityState + 0x80 (r::GlobalID)
 *     -> GlobalIDMap::GetPointer
 *     -> content::EntityArchetype*
 *     -> EntityArchetype + 0x0 (r::String m_strArchetypeName)
 *
 * r::String layout (object size 0x20):
 *   +0x00 storage base pointer
 *   +0x08 data pointer
 *   +0x10 inline capacity (uint32)
 *   +0x14 capacity (uint32)
 *   +0x18 length (uint32)
 */
class EntityArchetype
{
public:
    static constexpr std::uintptr_t kGlobalIdOffset = 0x80;
    static constexpr std::uintptr_t kNameOffset = 0x0;
    static constexpr std::size_t kStringObjectSize = 0x20;
    static constexpr std::size_t kDefaultMaxNameLength = 256;
    static constexpr std::size_t kAbsoluteMaxNameLength = 4096;

    /**
     * Reads the archetype GlobalID stored in an EntityState.
     * @param entityState Pointer to a coregame::EntityState instance.
     * @param outGlobalId Receives the non-zero archetype GlobalID.
     * @return true when the field was readable and non-zero.
     */
    static bool GetArchetypeGlobalId(
        const void *entityState,
        std::uint64_t &outGlobalId);

    /**
     * Reads a validated archetype name from a content::EntityArchetype.
     * @param archetype Pointer to the EntityArchetype instance.
     * @param outName Receives the printable ASCII name.
     * @param maxLength Maximum accepted name length.
     * @return true when the name was readable and valid.
     */
    static bool ReadArchetypeName(
        const void *archetype,
        std::string &outName,
        std::size_t maxLength = kDefaultMaxNameLength);

    /**
     * Resolves an archetype GlobalID through GlobalIDMap and reads its name.
     */
    static bool GetArchetypeNameFromGlobalId(
        std::uint64_t archetypeGlobalId,
        std::string &outName,
        std::size_t maxLength = kDefaultMaxNameLength);

    /**
     * Reads the archetype name for an EntityState.
     */
    static bool GetArchetypeName(
        const void *entityState,
        std::string &outName,
        std::size_t maxLength = kDefaultMaxNameLength);

    /**
     * Reads both the archetype GlobalID and its resolved name for an EntityState.
     */
    static bool GetArchetypeName(
        const void *entityState,
        std::uint64_t &outArchetypeGlobalId,
        std::string &outName,
        std::size_t maxLength = kDefaultMaxNameLength);
};

#endif // ENTITY_ARCHETYPE_H
