#include "ModuleHelper.h"

#include <windows.h>

std::string ModuleHelper::GetModuleName()
{
    return ORIGINAL_MODULE_NAME;
}

std::string ModuleHelper::GetModuleLoggerFileName()
{
    std::string moduleName = ModuleHelper::GetModuleName();
    return moduleName + ".log";
}

void* ModuleHelper::GetModuleBase(const char *moduleName)
{
    if (moduleName == nullptr || moduleName[0] == '\0')
        return nullptr;

    const HMODULE module = GetModuleHandleA(moduleName);
    if (module == nullptr)
        return nullptr;

    return reinterpret_cast<void*>(module);
}

void* ModuleHelper::ResolveRva(const char *moduleName, std::uintptr_t rva)
{
    void *base = GetModuleBase(moduleName);
    if (base == nullptr)
        return nullptr;

    return reinterpret_cast<void*>(
        reinterpret_cast<std::uintptr_t>(base) + rva);
}
