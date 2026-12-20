#include "Logger.h"
#include <SDK/Helper/ModuleHelper.h>

FILE *Logger::logInstance = nullptr;
const char *Logger::loggerName = nullptr;
int Logger::initialized = 0;

int Logger::Init(const char *loggerName)
{
    if (logInstance || initialized)
    {
        DebugLog("The Logger has already initialized!");
        return ERROR_ALREADY_INITIALIZED;
    }

    if (!loggerName || !loggerName[0])
    {
        DebugLog("The loggerName is empty!");
        return ERROR_EMPTY_LOGGER_NAME;
    }

    char localAppData[MAX_PATH]{};
    DWORD size = GetEnvironmentVariableA("LOCALAPPDATA", localAppData, MAX_PATH);

    if (size == 0 || size >= MAX_PATH)
    {
        DebugLog("Failed to fetch LocalAppData path");
        return ERROR_NO_LOCALAPPDATA;
    }

    Logger::loggerName = loggerName;

    char path[MAX_PATH]{};
    int written = snprintf(
        path,
        sizeof(path),
        "%s\\Remedy\\Control\\%s.log",
        localAppData,
        loggerName);

    if (written < 0 || static_cast<size_t>(written) >= sizeof(path))
    {
        DebugLog("Failed to create Plugin log path! Written: %d", written);
        return ERROR_LOG_PATH_FAILED;
    }

    errno_t result = fopen_s(&logInstance, path, "a");
    if (result != 0)
    {
        DebugLog("The fopen_s failed to open the file %s. Result: %d");
        return ERROR_LOG_FOPEN_FAILED;
    }
    else if (!logInstance)
    {
        DebugLog("The fopen_s has been opened but not defined the instance pointer!");
        return ERROR_LOG_FOPEN_FAILED;
    }

    initialized = 1;
    return 0;
}

int Logger::IsInitialized()
{
    return initialized != 0;
}

void Logger::Flush()
{
    if (!logInstance)
    {
        return;
    }

    fflush(logInstance);
}

void Logger::Close()
{
    if (!logInstance)
    {
        DebugLog("Logger is not initialzied!");
        return;
    }

    fclose(logInstance);

    loggerName = nullptr;
    logInstance = nullptr;
    initialized = 0;
}

void Logger::Log(const char *message, ...)
{
    if (!logInstance || !message)
    {
        return;
    }

    va_list args;
    va_start(args, message);

    fprintf(logInstance, "[%s - %s] ", loggerName, name);
    vfprintf(logInstance, message, args);
    fprintf(logInstance, "\n");

    va_end(args);
    fflush(logInstance);
}

void Logger::DebugLog(const char *message, ...)
{
    if (!message)
    {
        return;
    }

    FILE *logInstance = nullptr;
    std::string logPath = ModuleHelper::GetModuleLoggerFileName();

    errno_t result = fopen_s(&logInstance, logPath.c_str(), "a");
    if (result != 0 || !logInstance)
    {
        OutputDebugString("Failed to open debug log file!");
        return;
    }

    std::string moduleName = ModuleHelper::GetModuleName();

    va_list args;
    va_start(args, message);

    fprintf(logInstance, "[%s] ", moduleName.c_str());
    vfprintf(logInstance, message, args);
    fprintf(logInstance, "\n");

    va_end(args);

    fflush(logInstance);
    fclose(logInstance);
}