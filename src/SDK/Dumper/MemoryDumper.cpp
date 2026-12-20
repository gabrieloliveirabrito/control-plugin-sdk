#include "MemoryDumper.h"
#include "SDK/Core/Logger.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace Dumper
{
    namespace
    {
        Logger logger("MemoryDumper");
    }

    bool MemoryDumper::IsReadable(const void *address, size_t size)
    {
        if (!address || size == 0)
            return false;

        MEMORY_BASIC_INFORMATION info{};

        if (!VirtualQuery(address, &info, sizeof(info)))
            return false;

        if (info.State != MEM_COMMIT ||
            (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            return false;

        const uintptr_t start = reinterpret_cast<uintptr_t>(address);

        if (size > UINTPTR_MAX - start)
            return false;

        const uintptr_t end = start + size;
        const uintptr_t regionEnd =
            reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;

        return end <= regionEnd;
    }

    void MemoryDumper::Dump(
        const char *name,
        const void *address,
        size_t size)
    {
        logger.Log("========== %s ==========", name);
        logger.Log("Address: %p | Size: 0x%zX", address, size);

        if (!IsReadable(address, size))
        {
            logger.Log("Memory is not readable.");
            return;
        }

        const auto *bytes = static_cast<const uint8_t *>(address);

        for (size_t offset = 0; offset < size; offset += 16)
        {
            char hex[49]{};
            char ascii[17]{};

            const size_t count = (size - offset < 16)
                                     ? size - offset
                                     : 16;

            for (size_t i = 0; i < count; ++i)
            {
                std::snprintf(
                    hex + i * 3,
                    sizeof(hex) - i * 3,
                    "%02X ",
                    bytes[offset + i]);

                ascii[i] = (bytes[offset + i] >= 32 &&
                            bytes[offset + i] <= 126)
                               ? static_cast<char>(bytes[offset + i])
                               : '.';
            }

            logger.Log("+%08zX: %-48s |%s|", offset, hex, ascii);
        }
    }

    void MemoryDumper::DumpVTable(
        const char *name,
        const void *address,
        size_t entries)
    {
        logger.Log("========== VTABLE: %s ==========", name);

        if (!IsReadable(address, sizeof(uintptr_t)))
        {
            logger.Log("Invalid vtable address.");
            return;
        }

        uintptr_t vtable = 0;
        std::memcpy(&vtable, address, sizeof(vtable));

        logger.Log("VTable address: %p", reinterpret_cast<void *>(vtable));

        if (entries > SIZE_MAX / sizeof(uintptr_t) ||
            !IsReadable(reinterpret_cast<void *>(vtable),
                        entries * sizeof(uintptr_t)))
        {
            logger.Log("VTable memory is not readable.");
            return;
        }

        for (size_t i = 0; i < entries; ++i)
        {
            uintptr_t function = 0;

            std::memcpy(
                &function,
                reinterpret_cast<const void *>(
                    vtable + i * sizeof(uintptr_t)),
                sizeof(function));

            logger.Log(
                "VTable[%02zu]: %p",
                i,
                reinterpret_cast<void *>(function));
        }
    }
}