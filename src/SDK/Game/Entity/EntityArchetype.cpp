#include "SDK/Game/Entity/EntityArchetype.h"

#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Game/Entity/GlobalIDMap.h"

#include <cstring>
#include <exception>
#include <limits>
#include <utility>

namespace
{
    constexpr std::uintptr_t kStringDataPointerOffset = 0x08;
    constexpr std::uintptr_t kStringLengthOffset = 0x18;

    bool IsOffsetReadable(
        const void *base,
        std::uintptr_t offset,
        std::size_t size)
    {
        if (base == nullptr || size == 0)
            return false;

        const std::uintptr_t address =
            reinterpret_cast<std::uintptr_t>(base);

        if (offset > std::numeric_limits<std::uintptr_t>::max() - address)
            return false;

        if (size > std::numeric_limits<std::uintptr_t>::max() -
                       (address + offset))
        {
            return false;
        }

        return MemoryDumper::IsReadable(
            reinterpret_cast<const void *>(address + offset),
            size);
    }

    template <typename T>
    bool ReadAt(
        const void *base,
        std::uintptr_t offset,
        T &outValue)
    {
        if (!IsOffsetReadable(base, offset, sizeof(T)))
            return false;

        std::memcpy(
            &outValue,
            reinterpret_cast<const void *>(
                reinterpret_cast<std::uintptr_t>(base) + offset),
            sizeof(T));
        return true;
    }

    bool IsPrintableName(const char *data, std::size_t length)
    {
        if (data == nullptr || length == 0)
            return false;

        for (std::size_t i = 0; i < length; ++i)
        {
            const unsigned char value =
                static_cast<unsigned char>(data[i]);

            if (value < 0x20 || value > 0x7E)
                return false;
        }

        return true;
    }

    std::size_t ClampMaxLength(std::size_t maxLength)
    {
        if (maxLength == 0)
            return 0;

        return maxLength < EntityArchetype::kAbsoluteMaxNameLength
                   ? maxLength
                   : EntityArchetype::kAbsoluteMaxNameLength;
    }

    bool ReadNameImpl(
        const void *archetype,
        std::string &outName,
        std::size_t maxLength)
    {
        if (archetype == nullptr)
            return false;

        const std::size_t limit = ClampMaxLength(maxLength);
        if (limit == 0)
            return false;

        if (!MemoryDumper::IsReadable(
                archetype,
                EntityArchetype::kStringObjectSize))
        {
            return false;
        }

        std::uint64_t dataPointerValue = 0;
        std::uint32_t length = 0;

        if (!ReadAt(
                archetype,
                EntityArchetype::kNameOffset + kStringDataPointerOffset,
                dataPointerValue) ||
            !ReadAt(
                archetype,
                EntityArchetype::kNameOffset + kStringLengthOffset,
                length))
        {
            return false;
        }

        if (dataPointerValue == 0 || length == 0 ||
            static_cast<std::size_t>(length) > limit)
        {
            return false;
        }

        const void *dataPointer = reinterpret_cast<const void *>(
            static_cast<std::uintptr_t>(dataPointerValue));

        if (!MemoryDumper::IsReadable(dataPointer, length))
            return false;

        const char *data = static_cast<const char *>(dataPointer);
        if (!IsPrintableName(data, length))
            return false;

        outName.assign(data, length);
        return true;
    }
}

bool EntityArchetype::GetArchetypeGlobalId(
    const void *entityState,
    std::uint64_t &outGlobalId)
{
    outGlobalId = 0;

    try
    {
        if (entityState == nullptr)
            return false;

        std::uint64_t globalId = 0;
        if (!ReadAt(
                entityState,
                kGlobalIdOffset,
                globalId) ||
            globalId == 0)
        {
            return false;
        }

        outGlobalId = globalId;
        return true;
    }
    catch (const std::exception &)
    {
        outGlobalId = 0;
        return false;
    }
    catch (...)
    {
        outGlobalId = 0;
        return false;
    }
}

bool EntityArchetype::ReadArchetypeName(
    const void *archetype,
    std::string &outName,
    std::size_t maxLength)
{
    outName.clear();

    try
    {
        return ReadNameImpl(archetype, outName, maxLength);
    }
    catch (const std::exception &)
    {
        outName.clear();
        return false;
    }
    catch (...)
    {
        outName.clear();
        return false;
    }
}

bool EntityArchetype::GetArchetypeNameFromGlobalId(
    std::uint64_t archetypeGlobalId,
    std::string &outName,
    std::size_t maxLength)
{
    outName.clear();

    try
    {
        if (archetypeGlobalId == 0)
            return false;

        const void *archetype = GlobalIDMap::GetPointer(archetypeGlobalId);
        if (archetype == nullptr)
            return false;

        return ReadNameImpl(archetype, outName, maxLength);
    }
    catch (const std::exception &)
    {
        outName.clear();
        return false;
    }
    catch (...)
    {
        outName.clear();
        return false;
    }
}

bool EntityArchetype::GetArchetypeName(
    const void *entityState,
    std::string &outName,
    std::size_t maxLength)
{
    std::uint64_t archetypeGlobalId = 0;
    return GetArchetypeName(
        entityState,
        archetypeGlobalId,
        outName,
        maxLength);
}

bool EntityArchetype::GetArchetypeName(
    const void *entityState,
    std::uint64_t &outArchetypeGlobalId,
    std::string &outName,
    std::size_t maxLength)
{
    outArchetypeGlobalId = 0;
    outName.clear();

    try
    {
        std::uint64_t globalId = 0;
        if (!GetArchetypeGlobalId(entityState, globalId))
            return false;

        std::string name;
        if (!GetArchetypeNameFromGlobalId(
                globalId,
                name,
                maxLength))
        {
            return false;
        }

        outArchetypeGlobalId = globalId;
        outName = std::move(name);
        return true;
    }
    catch (const std::exception &)
    {
        outArchetypeGlobalId = 0;
        outName.clear();
        return false;
    }
    catch (...)
    {
        outArchetypeGlobalId = 0;
        outName.clear();
        return false;
    }
}
