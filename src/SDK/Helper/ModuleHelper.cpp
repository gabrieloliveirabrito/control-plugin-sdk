#include "ModuleHelper.h"

std::string ModuleHelper::GetModuleName()
{
    return ORIGINAL_MODULE_NAME;
}

std::string ModuleHelper::GetModuleLoggerFileName()
{
    std::string moduleName = ModuleHelper::GetModuleName();
    return moduleName + ".log";
}