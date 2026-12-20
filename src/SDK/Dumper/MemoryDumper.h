#ifndef MEMORY_DUMPER_H
#define MEMORY_DUMPER_H

#include <SDK/Core/Logger.h>

class MemoryDumper
{
private:
    static Logger logger;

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

#endif