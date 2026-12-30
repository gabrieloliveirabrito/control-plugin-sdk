#include "SDK/Input/Mouse.h"

#include <atomic>
#include <mutex>

namespace
{
    std::atomic<bool> g_buttonPressedState[8]{};
    std::atomic<bool> g_buttonReleasedState[8]{};

    std::mutex g_mousePositionMutex;
    bool g_hasPreviousPosition = false;
    POINT g_previousPosition{};

    bool IsVirtualButtonValid(int virtualButton)
    {
        return virtualButton >= VK_LBUTTON &&
               virtualButton <= VK_XBUTTON2;
    }

    bool ReadVirtualButtonDown(int virtualButton)
    {
        if (!IsVirtualButtonValid(virtualButton))
            return false;

        return (GetAsyncKeyState(virtualButton) & 0x8000) != 0;
    }

    bool ReadEdge(
        std::atomic<bool> *states,
        int index,
        bool currentDown)
    {
        const bool wasDown = states[index].exchange(
            currentDown,
            std::memory_order_acq_rel);
        return currentDown && !wasDown;
    }

    bool ReadReleaseEdge(
        std::atomic<bool> *states,
        int index,
        bool currentDown)
    {
        const bool wasDown = states[index].exchange(
            currentDown,
            std::memory_order_acq_rel);
        return !currentDown && wasDown;
    }
}

bool Mouse::IsButtonDown(MouseButton button)
{
    try
    {
        return ReadVirtualButtonDown(static_cast<int>(button));
    }
    catch (...)
    {
        return false;
    }
}

bool Mouse::IsButtonUp(MouseButton button)
{
    try
    {
        return !ReadVirtualButtonDown(static_cast<int>(button));
    }
    catch (...)
    {
        return false;
    }
}

bool Mouse::IsButtonPressed(MouseButton button)
{
    try
    {
        const int virtualButton = static_cast<int>(button);
        if (!IsVirtualButtonValid(virtualButton))
            return false;

        return ReadEdge(
            g_buttonPressedState,
            virtualButton,
            ReadVirtualButtonDown(virtualButton));
    }
    catch (...)
    {
        return false;
    }
}

bool Mouse::IsButtonReleased(MouseButton button)
{
    try
    {
        const int virtualButton = static_cast<int>(button);
        if (!IsVirtualButtonValid(virtualButton))
            return false;

        return ReadReleaseEdge(
            g_buttonReleasedState,
            virtualButton,
            ReadVirtualButtonDown(virtualButton));
    }
    catch (...)
    {
        return false;
    }
}

bool Mouse::GetPosition(int &x, int &y)
{
    try
    {
        POINT position{};
        if (!GetCursorPos(&position))
            return false;

        x = position.x;
        y = position.y;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool Mouse::GetPositionDelta(int &deltaX, int &deltaY)
{
    try
    {
        POINT position{};
        if (!GetCursorPos(&position))
            return false;

        std::lock_guard<std::mutex> lock(g_mousePositionMutex);
        if (!g_hasPreviousPosition)
        {
            g_previousPosition = position;
            g_hasPreviousPosition = true;
            deltaX = 0;
            deltaY = 0;
            return true;
        }

        deltaX = position.x - g_previousPosition.x;
        deltaY = position.y - g_previousPosition.y;
        g_previousPosition = position;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

void Mouse::Reset()
{
    for (int i = 0; i < 8; ++i)
    {
        g_buttonPressedState[i].store(false, std::memory_order_release);
        g_buttonReleasedState[i].store(false, std::memory_order_release);
    }

    std::lock_guard<std::mutex> lock(g_mousePositionMutex);
    g_hasPreviousPosition = false;
}
