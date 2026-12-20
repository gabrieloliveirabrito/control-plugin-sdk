#ifndef LOGGER_H
#define LOGGER_H

#include <windows.h>
#include <cstring>
#include <string>

class Logger
{
    private:
        const char* name;

        static FILE* logInstance;
        static const char* loggerName;
        static int initialized;

    public:
        constexpr explicit Logger(const char* loggerName) : name(loggerName) {}

        static int Init(const char* loggerName);
        static int IsInitialized();

        static void Flush();
        static void Close();

        void Log(const char* message, ...);
        static void DebugLog(const char* message, ...);

        static const int ERROR_NOT_INITIALIZED = -1;
        static const int ERROR_EMPTY_LOGGER_NAME = -2;
        static const int ERROR_NO_LOCALAPPDATA = -3;
        static const int ERROR_LOGGER_NAME_MAX_SIZE = -4;
        static const int ERROR_LOG_PATH_FAILED = -5;
        static const int ERROR_LOG_FOPEN_FAILED = -6;
        static const int ERROR_LOG_ALREADY_INITIALIZED = -7;
};

#endif