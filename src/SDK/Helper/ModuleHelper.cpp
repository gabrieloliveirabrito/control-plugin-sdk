#include "ModuleHelper.h"

std::string ModuleHelper::GetModuleName()
{
    return ORIGINAL_MODULE_NAME;
}

char *ModuleHelper::GetModuleLoggerFileName()
{
    std::string moduleName = ModuleHelper::GetModuleName();
    char fileName[1024];

    sprintf(fileName, "%s.log", moduleName);
    return fileName;
}