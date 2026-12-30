#include "Logger.h"
#include <SDK/Helper/ModuleHelper.h>
#include <stdarg.h>
#include <cstdio>
#include <time.h>

bool Logger::LogLevelEnabled(const LogLevel level)
{
    return this->logLevel <= level;
}

// Helper function to return level prefix string for use with vfprintf
const char* Logger::GetLevelPrefix(const LogLevel level)
{
    switch (level)
    {
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warn:
            return "WARN";
        case LogLevel::Error:
            return "ERROR";
        case LogLevel::Critical:
            return "CRITICAL";
        case LogLevel::Debug:
            return "DEBUG";
        default:
            return "LOG";
    }
}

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

// Main Log method - logs with severity prefix and timestamp using vfprintf
void Logger::Log(const LogLevel level, const char* message, va_list args)
{
    if (!logInstance || !LogLevelEnabled(level))
    {
        return;
    }

    // Get timestamp for this log entry
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    
    char buffer[64];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
    
    // Build the full prefix string using C-style concatenation for vfprintf
    const char* plugin_name = loggerName;
    const char* logger_name = name;
    const char* level_prefix = GetLevelPrefix(level);
    
    fprintf(logInstance, "[%s - %s %s] %s:", buffer, plugin_name, logger_name, level_prefix);
    vfprintf(logInstance, message, args);
    fprintf(logInstance, "\n");

    va_end(args);
    fflush(logInstance);
}

void Logger::DebugLog(const char* message, ...)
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
    vfprintf(logInstance, "DEBUG: ", args);
    vfprintf(logInstance, message, args);
    fprintf(logInstance, "\n");

    va_end(args);

    fflush(logInstance);
    fclose(logInstance);
}

// Convenience methods delegate to Log with appropriate level prefix
void Logger::Info(const char* format, ...)
{
    if (!logInstance)
    {
        Logger::DebugLog("Logger is not initialized!");
        return;
    }
    
    va_list args;
    va_start(args, format);
    
    Logger::Log(LogLevel::Info, format, args);
}

void Logger::Warn(const char* format, ...)
{
    if (!logInstance)
    {
        Logger::DebugLog("Logger is not initialized!");
        return;
    }
    
    va_list args;
    va_start(args, format);
    
    Logger::Log(LogLevel::Warn, format, args);
}

void Logger::Error(const char* format, ...)
{
    if (!logInstance)
    {
        Logger::DebugLog("Logger is not initialized!");
        return;
    }
    
    va_list args;
    va_start(args, format);
    
    Logger::Log(LogLevel::Error, format, args);
}

void Logger::Critical(const char* format, ...)
{
    if (!logInstance)
    {
        Logger::DebugLog("Logger is not initialized!");
        return;
    }
    
    va_list args;
    va_start(args, format);
    
    Logger::Log(LogLevel::Critical, format, args);
}

void Logger::Debug(const char* format, ...)
{
    if (!logInstance)
    {
        Logger::DebugLog("Logger is not initialized!");
        return;
    }
    
    va_list args;
    va_start(args, format);
    
    Logger::Log(LogLevel::Debug, format, args);
}