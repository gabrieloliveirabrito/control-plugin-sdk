#include "SDK/Game/Entity/GlobalIDMap.h"

#include "SDK/Core/Logger.h"
#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Helper/ModuleHelper.h"

#include <windows.h>

#include <cstring>
#include <mutex>

namespace
{
    constexpr const char *kRlModuleNames[] = {
        "rl_rmdwin10_f.dll",
        "rl_rmdwin7_f.dll",
    };

    constexpr const char *kGetInstanceSymbol =
        "?getInstance@GlobalIDMap@r@@SAPEAV12@XZ";
    constexpr const char *kGetNumEntriesSymbol =
        "?getNumEntries@GlobalIDMap@r@@QEBAHXZ";
    constexpr const char *kGetMaxEntriesSymbol =
        "?getMaxEntries@GlobalIDMap@r@@QEBAHXZ";
    constexpr const char *kGetValidityNumberSymbol =
        "?getValidityNumber@GlobalIDMap@r@@SAIXZ";
    constexpr const char *kGetPointerSymbol =
        "?getPointer@GlobalIDMap@r@@QEBAPEAXAEBVGlobalID@2@@Z";
    constexpr const char *kGetGlobalIDListSymbol =
        "?getGlobalIDList@GlobalIDMap@r@@QEBAXGAEAV?$Vector@VGlobalID@r@@V?$ScratchPadAllocator@VGlobalID@r@@@2@@2@@Z";
    constexpr const char *kScratchPadFreeSymbol =
        "?free@ScratchPad@r@@YAXPEAX@Z";

    // Confirmed layout offsets in r::GlobalIDMap (rl_rmdwin10_f.dll):
    //   +0x28 : Invalid GlobalID
    //   +0x30 : removed entry count
    //   +0x38 : allocated entry count
    //   +0x40 : capacity (entry count)
    //   +0x48 : Empty GlobalID
    //   +0x58 : entry array (16 bytes per entry: { id, pointer })
    constexpr std::uintptr_t kInvalidIdOffset = 0x28;
    constexpr std::uintptr_t kCapacityOffset = 0x40;
    constexpr std::uintptr_t kEmptyIdOffset = 0x48;
    constexpr std::uintptr_t kEntriesOffset = 0x58;

    // The live map can grow to several million slots (e.g. 4 MiB slots =
    // 64 MB of entries), so allow generous capacities while bounding reads.
    constexpr std::size_t kMaxSnapshotEntries = 1u << 24;
    constexpr int kSnapshotAttempts = 8;

    // Mirrors r::Vector<r::GlobalID, r::ScratchPadAllocator<r::GlobalID>>.
    struct RawGlobalIDVector
    {
        std::uint64_t *data;
        std::uint32_t count;
        std::uint32_t capacity;
    };

    struct RawMapEntry
    {
        std::uint64_t globalId;
        std::uint64_t pointer;
    };

    static_assert(sizeof(RawGlobalIDVector) == 16, "Unexpected Vector layout");
    static_assert(sizeof(RawMapEntry) == 16, "Unexpected GlobalIDMap entry layout");

    using GetInstanceFn = void *(*)();
    using GetNumEntriesFn = int (*)(const void *);
    using GetMaxEntriesFn = int (*)(const void *);
    using GetValidityNumberFn = std::uint32_t (*)();
    using GetPointerFn = void *(*)(const void *, const std::uint64_t *);
    using GetGlobalIDListFn =
        void (*)(const void *, std::uint16_t, RawGlobalIDVector *);
    using ScratchPadFreeFn = void (*)(void *);

    struct GlobalIDMapApi
    {
        bool resolved = false;
        GetInstanceFn getInstance = nullptr;
        GetNumEntriesFn getNumEntries = nullptr;
        GetMaxEntriesFn getMaxEntries = nullptr;
        GetValidityNumberFn getValidityNumber = nullptr;
        GetPointerFn getPointer = nullptr;
        GetGlobalIDListFn getGlobalIDList = nullptr;
        ScratchPadFreeFn scratchPadFree = nullptr;
    };

    std::mutex &GetApiMutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    GlobalIDMapApi &GetApi()
    {
        static GlobalIDMapApi api;
        return api;
    }

    Logger &GetLogger()
    {
        static Logger logger("GlobalIDMap");
        return logger;
    }

    template <typename Function>
    bool LoadSymbol(HMODULE module, const char *name, Function &outFunction)
    {
        FARPROC proc = GetProcAddress(module, name);
        if (proc == nullptr)
            return false;

        static_assert(sizeof(Function) == sizeof(proc), "Unexpected FARPROC size");
        std::memcpy(&outFunction, &proc, sizeof(outFunction));
        return true;
    }

    bool ResolveApiLocked(GlobalIDMapApi &api)
    {
        if (api.resolved)
            return true;

        for (const char *moduleName : kRlModuleNames)
        {
            HMODULE module = reinterpret_cast<HMODULE>(
                ModuleHelper::GetModuleBase(moduleName));
            if (module == nullptr)
                continue;

            GlobalIDMapApi candidate{};
            if (!LoadSymbol(module, kGetInstanceSymbol, candidate.getInstance) ||
                !LoadSymbol(module, kGetNumEntriesSymbol, candidate.getNumEntries) ||
                !LoadSymbol(module, kGetMaxEntriesSymbol, candidate.getMaxEntries) ||
                !LoadSymbol(module, kGetValidityNumberSymbol, candidate.getValidityNumber) ||
                !LoadSymbol(module, kGetPointerSymbol, candidate.getPointer) ||
                !LoadSymbol(module, kGetGlobalIDListSymbol, candidate.getGlobalIDList))
            {
                continue;
            }

            // Optional helper used to release the ScratchPad-backed vector.
            LoadSymbol(module, kScratchPadFreeSymbol, candidate.scratchPadFree);

            candidate.resolved = true;
            api = candidate;
            GetLogger().Info("Resolved GlobalIDMap exports from %s", moduleName);
            return true;
        }

        return false;
    }

    GlobalIDMapApi *GetResolvedApi()
    {
        std::lock_guard<std::mutex> lock(GetApiMutex());
        GlobalIDMapApi &api = GetApi();
        if (!ResolveApiLocked(api))
            return nullptr;
        return &api;
    }

    template <typename T>
    bool SafeRead(std::uintptr_t address, T &outValue)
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

bool GlobalIDMap::IsAvailable()
{
    return GetResolvedApi() != nullptr;
}

void *GlobalIDMap::GetInstance()
{
    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return nullptr;

    return api->getInstance();
}

int GlobalIDMap::GetNumEntries()
{
    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return 0;

    void *instance = api->getInstance();
    if (instance == nullptr)
        return 0;

    return api->getNumEntries(instance);
}

int GlobalIDMap::GetMaxEntries()
{
    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return 0;

    void *instance = api->getInstance();
    if (instance == nullptr)
        return 0;

    return api->getMaxEntries(instance);
}

std::uint32_t GlobalIDMap::GetValidityNumber()
{
    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return 0;

    return api->getValidityNumber();
}

void *GlobalIDMap::GetPointer(std::uint64_t globalId)
{
    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return nullptr;

    void *instance = api->getInstance();
    if (instance == nullptr)
        return nullptr;

    return api->getPointer(instance, &globalId);
}

std::uint16_t GlobalIDMap::GetClassId(std::uint64_t globalId)
{
    return static_cast<std::uint16_t>(globalId & 0x3FFFULL);
}

std::uint64_t GlobalIDMap::GetId(std::uint64_t globalId)
{
    return (globalId >> 14) & 0x0000FFFFFFFFFFFFULL;
}

bool GlobalIDMap::GetGlobalIDList(
    std::uint16_t classId,
    std::vector<std::uint64_t> &outGlobalIds)
{
    outGlobalIds.clear();

    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return false;

    void *instance = api->getInstance();
    if (instance == nullptr)
        return false;

    RawGlobalIDVector vector{};
    api->getGlobalIDList(instance, classId, &vector);

    if (vector.data != nullptr && vector.count > 0)
    {
        outGlobalIds.assign(
            vector.data,
            vector.data + vector.count);
    }

    // Bit 30 marks a non-owning buffer; ScratchPad allocations have it clear.
    if (vector.data != nullptr &&
        (vector.capacity & 0x40000000u) == 0 &&
        api->scratchPadFree != nullptr)
    {
        api->scratchPadFree(vector.data);
    }

    return true;
}

bool GlobalIDMap::Snapshot(std::vector<Entry> &outEntries)
{
    outEntries.clear();

    GlobalIDMapApi *api = GetResolvedApi();
    if (api == nullptr)
        return false;

    void *instance = api->getInstance();
    if (instance == nullptr)
        return false;

    const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(instance);

    for (int attempt = 0; attempt < kSnapshotAttempts; ++attempt)
    {
        const std::uint32_t validityBefore = api->getValidityNumber();

        std::uint64_t invalidId = 0;
        std::uint64_t emptyId = 0;
        std::uint64_t capacity = 0;
        std::uint64_t entriesAddress = 0;

        if (!SafeRead(base + kInvalidIdOffset, invalidId) ||
            !SafeRead(base + kEmptyIdOffset, emptyId) ||
            !SafeRead(base + kCapacityOffset, capacity) ||
            !SafeRead(base + kEntriesOffset, entriesAddress))
        {
            return false;
        }

        if (capacity == 0 ||
            capacity > kMaxSnapshotEntries ||
            entriesAddress == 0)
        {
            GetLogger().Warn(
                "Invalid GlobalIDMap snapshot parameters: capacity=%llu entries=%p max=%zu",
                static_cast<unsigned long long>(capacity),
                reinterpret_cast<void *>(
                    static_cast<std::uintptr_t>(entriesAddress)),
                kMaxSnapshotEntries);
            return false;
        }

        std::vector<RawMapEntry> rawEntries(static_cast<std::size_t>(capacity));
        const std::size_t bytesToRead =
            rawEntries.size() * sizeof(RawMapEntry);

        SIZE_T bytesRead = 0;
        const BOOL readOk = ReadProcessMemory(
            GetCurrentProcess(),
            reinterpret_cast<const void *>(
                static_cast<std::uintptr_t>(entriesAddress)),
            rawEntries.data(),
            bytesToRead,
            &bytesRead);

        std::uint64_t capacityAfter = 0;
        std::uint64_t entriesAfter = 0;
        const bool fieldsStable =
            SafeRead(base + kCapacityOffset, capacityAfter) &&
            SafeRead(base + kEntriesOffset, entriesAfter) &&
            capacityAfter == capacity &&
            entriesAfter == entriesAddress;
        const std::uint32_t validityAfter = api->getValidityNumber();

        if (!readOk ||
            bytesRead != bytesToRead ||
            !fieldsStable ||
            validityAfter != validityBefore)
        {
            if (attempt + 1 == kSnapshotAttempts)
            {
                GetLogger().Warn(
                    "GlobalIDMap snapshot failed after %d attempts: readOk=%d bytes=%llu/%llu fieldsStable=%d validity=%u->%u lastError=%lu",
                    kSnapshotAttempts,
                    static_cast<int>(readOk),
                    static_cast<unsigned long long>(bytesRead),
                    static_cast<unsigned long long>(bytesToRead),
                    static_cast<int>(fieldsStable),
                    validityBefore,
                    validityAfter,
                    static_cast<unsigned long>(
                        readOk ? 0 : GetLastError()));
            }
            continue;
        }

        outEntries.reserve(static_cast<std::size_t>(api->getNumEntries(instance)));

        for (const RawMapEntry &raw : rawEntries)
        {
            if (raw.globalId == 0 ||
                raw.globalId == invalidId ||
                raw.globalId == emptyId ||
                raw.pointer == 0)
            {
                continue;
            }

            const std::uint16_t classId = GetClassId(raw.globalId);
            if (classId == 0)
                continue;

            Entry entry{};
            entry.globalId = raw.globalId;
            entry.classId = classId;
            entry.id = GetId(raw.globalId);
            entry.pointer = reinterpret_cast<void *>(
                static_cast<std::uintptr_t>(raw.pointer));
            outEntries.push_back(entry);
        }

        return true;
    }

    return false;
}
