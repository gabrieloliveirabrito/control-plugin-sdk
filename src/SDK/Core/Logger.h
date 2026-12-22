#ifndef LOGGER_H
#define LOGGER_H

#include <windows.h>
#include <cstring>
#include <string>

enum class LogLevel : int
{
    Info = 0,
    Warn = 1,
    Error = 2,
    Critical = 3,
    Debug = 4
};

class Logger
{
private:
    const char *name;
    LogLevel logLevel = LogLevel::Info;

    static FILE *logInstance;
    static const char *loggerName;
    static int initialized;

    bool LogLevelEnabled(const LogLevel level);
    // Helper function to return level prefix string for use with vfprintf
    static const char *GetLevelPrefix(const LogLevel level);

    void Log(const LogLevel level, const char *message, va_list args);

public:
    constexpr explicit Logger(const char *loggerName) : name(loggerName) {}

    static int Init(const char *loggerName);
    static int IsInitialized();

    static void Flush();
    static void Close();

    static void DebugLog(const char *message, ...);

    // Convenience methods with log levels (use std::format for formatting)
    void Info(const char *format, ...);
    void Warn(const char *format, ...);
    void Error(const char *format, ...);
    void Critical(const char *format, ...);
    void Debug(const char *format, ...);

    static const int ERROR_NOT_INITIALIZED = -1;
    static const int ERROR_EMPTY_LOGGER_NAME = -2;
    static const int ERROR_NO_LOCALAPPDATA = -3;
    static const int ERROR_LOGGER_NAME_MAX_SIZE = -4;
    static const int ERROR_LOG_PATH_FAILED = -5;
    static const int ERROR_LOG_FOPEN_FAILED = -6;
    static const int ERROR_LOG_ALREADY_INITIALIZED = -7;
};

#endif