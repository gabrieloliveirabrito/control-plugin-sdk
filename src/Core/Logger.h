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
        static char* loggerName;
        static int initialized;

    public:
        constexpr explicit Logger(const char* loggerName) : name(loggerName) {}

        static int Init(const char* loggerName);
        static int IsInitialized();

        static void Flush();
        static void Close();

        void Log(const char* message, ...);
};

#endif