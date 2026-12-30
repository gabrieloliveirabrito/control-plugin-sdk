#ifndef MODULE_HELPER_H
#define MODULE_HELPER_H

#include <cstdint>
#include <string>

#ifndef ORIGINAL_MODULE_NAME
#define ORIGINAL_MODULE_NAME "Unknown"
#endif

namespace ModuleHelper
{
    std::string GetModuleName();
    std::string GetModuleLoggerFileName();

    /**
     * Returns the base address of an already loaded module.
     * @param moduleName Module file name, for example "coregame_rmdwin10_f.dll"
     * @return Module base address or nullptr when the module is not loaded
     */
    void* GetModuleBase(const char *moduleName);

    /**
     * Resolves an RVA against the base address of an already loaded module.
     * @param moduleName Module file name
     * @param rva Relative virtual address from the module image base
     * @return Absolute address or nullptr when the module is not loaded
     */
    void* ResolveRva(const char *moduleName, std::uintptr_t rva);
}

#endif
