#ifndef MODULE_HELPER_H
#define MODULE_HELPER_H

#include <string>

#ifndef ORIGINAL_MODULE_NAME
#define ORIGINAL_MODULE_NAME "Unknown"
#endif

namespace ModuleHelper
{
    std::string GetModuleName();
    std::string GetModuleLoggerFileName();
}

#endif