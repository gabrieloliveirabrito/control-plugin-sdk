#ifndef MEMORY_DUMPER_H
#define MEMORY_DUMPER_H

#include <windows.h>
#include <cstddef>

namespace Dumper
{
    class MemoryDumper
    {
    public:
        static bool IsReadable(const void *address, size_t size);

        static void Dump(
            const char *name,
            const void *address,
            size_t size);

        static void DumpVTable(
            const char *name,
            const void *address,
            size_t entries);
    };
}

#endif