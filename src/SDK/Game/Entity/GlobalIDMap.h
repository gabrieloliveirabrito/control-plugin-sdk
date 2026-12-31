#ifndef GLOBAL_ID_MAP_H
#define GLOBAL_ID_MAP_H

#include <cstdint>
#include <vector>

/**
 * Read-only access to the game's r::GlobalIDMap (rl_rmdwin10/rmdwin7_f.dll).
 *
 * A GlobalID is a 64-bit value packed as:
 *   bits  0..13 : class/type id  (GlobalID::getClassID)
 *   bits 14..61 : object id      (GlobalID::getID)
 *   bits 62..63 : network owner  (GlobalID::getNetworkRole)
 *
 * Evidence: CONFIRMED via rl_rmdwin10_f.dll decompilation
 * (?getPointer@GlobalIDMap, ?registerID@GlobalIDMap,
 *  ?getGlobalIDList@GlobalIDMap, ?getClassID, ?getID).
 */
class GlobalIDMap
{
public:
    struct Entry
    {
        std::uint64_t globalId = 0;
        std::uint16_t classId = 0;
        std::uint64_t id = 0;
        void *pointer = nullptr;
    };

    /** Returns true when the GlobalIDMap exports could be resolved. */
    static bool IsAvailable();

    /** Returns the GlobalIDMap singleton pointer (may be null before creation). */
    static void *GetInstance();

    /** Number of active registrations (r::GlobalIDMap::getNumEntries). */
    static int GetNumEntries();

    /** Current map capacity (r::GlobalIDMap::getMaxEntries). */
    static int GetMaxEntries();

    /** Monotonic validity counter incremented on register/unregister. */
    static std::uint32_t GetValidityNumber();

    /** Resolves a GlobalID to its registered object pointer. */
    static void *GetPointer(std::uint64_t globalId);

    /** Convenience wrapper using the packed GlobalID accessors. */
    static std::uint16_t GetClassId(std::uint64_t globalId);
    static std::uint64_t GetId(std::uint64_t globalId);

    /**
     * Calls r::GlobalIDMap::getGlobalIDList(classId, vector), returning all
     * registered GlobalIDs matching the requested 14-bit class id.
     */
    static bool GetGlobalIDList(
        std::uint16_t classId,
        std::vector<std::uint64_t> &outGlobalIds);

    /**
     * Takes a consistent snapshot of all currently registered entries.
     * Entries are retried if the map's validity counter changes mid-read.
     */
    static bool Snapshot(std::vector<Entry> &outEntries);
};

#endif // GLOBAL_ID_MAP_H
