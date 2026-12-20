#include "Logger.h"

FILE *Logger::logInstance = nullptr;
char* Logger::loggerName = nullptr;
int Logger::initialized = 0;

int Logger::Init(const char *loggerName)
{
    if (logInstance || initialized)
    {
        return ERROR_NOT_INITIALIZED;
    }

    if (!loggerName || !loggerName[0])
    {
        return ERROR_EMPTY_LOGGER_NAME;
    }

    char localAppData[MAX_PATH] { };
    DWORD size = GetEnvironmentVariableA("LOCALAPPDATA", localAppData, MAX_PATH);

    if (size == 0 || size >= MAX_PATH)
    {
        return ERROR_NO_LOCALAPPDATA;
    }

    constexpr size_t LoggerNameSize = sizeof(Logger::loggerName);
    const size_t nameLength = strlen(loggerName);

    if (nameLength >= LoggerNameSize)
    {
        return ERROR_LOGGER_NAME_MAX_SIZE;
    }
    memcpy(Logger::loggerName, loggerName, nameLength + 1);

    char path[MAX_PATH] { };
    int written = snprintf(
        path,
        sizeof(path),
        "%s\\Remedy\\Control\\%s.log",
        localAppData,
        loggerName
    );

    if (written < 0 || written >= MAX_PATH - (int)size)
    {
        return ERROR_LOG_PATH_FAILED;
    }

    if (fopen_s(&logInstance, path, "a") != 0 || !logInstance)
    {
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
        return;
    }

    fclose(logInstance);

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