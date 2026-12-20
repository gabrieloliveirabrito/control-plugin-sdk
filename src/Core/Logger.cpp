#include "Logger.h"

FILE *Logger::logInstance = nullptr;
char* Logger::loggerName = nullptr;
int Logger::initialized = 0;

int Logger::Init(const char *loggerName)
{
    if (logInstance || initialized)
    {
        return -1;
    }

    char path[MAX_PATH];
    DWORD size = GetEnvironmentVariableA("LOCALAPPDATA", path, MAX_PATH);

    if (size == 0 || size >= MAX_PATH)
    {
        return -1;
    }

    strcpy(Logger::loggerName, loggerName);

    int written = snprintf(
        path + size,
        MAX_PATH - size,
        "\\Remedy\\Control\\%s.log",
        loggerName);

    if (written < 0 || written >= MAX_PATH - (int)size)
    {
        return -2;
    }

    if (fopen_s(&logInstance, path, "a") != 0 || !logInstance)
    {
        return -3;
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