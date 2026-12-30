#include "SDK/Input/Input.h"

#include <atomic>
#include <map>
#include <mutex>

namespace
{
    constexpr int kMinVirtualKey = 0x01;
    constexpr int kMaxVirtualKey = 0xFE;
    constexpr int kMinKeyboardKey = 0x08; // Skip VK_LBUTTON..VK_XBUTTON2

    std::atomic<bool> g_keyPressedState[256]{};
    std::atomic<bool> g_keyReleasedState[256]{};
    std::atomic<bool> g_buttonPressedState[8]{};
    std::atomic<bool> g_buttonReleasedState[8]{};

    std::mutex g_mousePositionMutex;
    bool g_hasPreviousPosition = false;
    POINT g_previousPosition{};

    std::mutex g_comboStateMutex;
    std::map<KeyCombo, bool> g_comboPressedState;
    std::map<KeyCombo, bool> g_comboReleasedState;

    bool IsVirtualKeyValid(int virtualKey)
    {
        return virtualKey >= kMinVirtualKey &&
               virtualKey <= kMaxVirtualKey;
    }

    bool IsVirtualButtonValid(int virtualButton)
    {
        return virtualButton >= VK_LBUTTON &&
               virtualButton <= VK_XBUTTON2;
    }

    bool ReadVirtualKeyDown(int virtualKey)
    {
        if (!IsVirtualKeyValid(virtualKey))
            return false;

        return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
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

    bool ReadKeyComboDown(const KeyCombo &combo)
    {
        if (combo.IsEmpty())
            return false;

        for (int virtualKey = kMinVirtualKey;
             virtualKey <= kMaxVirtualKey;
             ++virtualKey)
        {
            if (!combo.Contains(static_cast<Key>(virtualKey)))
                continue;

            if (!ReadVirtualKeyDown(virtualKey))
                return false;
        }
        return true;
    }

    bool ReadComboEdge(
        std::map<KeyCombo, bool> &states,
        const KeyCombo &combo,
        bool currentDown,
        bool pressedEdge)
    {
        std::lock_guard<std::mutex> lock(g_comboStateMutex);
        bool &wasDown = states[combo];
        const bool result = pressedEdge
            ? (currentDown && !wasDown)
            : (!currentDown && wasDown);
        wasDown = currentDown;
        return result;
    }
}

bool Keyboard::IsKeyDown(Key key)
{
    try
    {
        return ReadVirtualKeyDown(static_cast<int>(key));
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyUp(Key key)
{
    try
    {
        return !ReadVirtualKeyDown(static_cast<int>(key));
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyPressed(Key key)
{
    try
    {
        const int virtualKey = static_cast<int>(key);
        if (!IsVirtualKeyValid(virtualKey))
            return false;

        return ReadEdge(
            g_keyPressedState,
            virtualKey,
            ReadVirtualKeyDown(virtualKey));
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyReleased(Key key)
{
    try
    {
        const int virtualKey = static_cast<int>(key);
        if (!IsVirtualKeyValid(virtualKey))
            return false;

        return ReadReleaseEdge(
            g_keyReleasedState,
            virtualKey,
            ReadVirtualKeyDown(virtualKey));
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyDown(const KeyCombo &combo)
{
    try
    {
        return ReadKeyComboDown(combo);
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyUp(const KeyCombo &combo)
{
    try
    {
        return !ReadKeyComboDown(combo);
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyPressed(const KeyCombo &combo)
{
    try
    {
        if (combo.IsEmpty())
            return false;

        return ReadComboEdge(
            g_comboPressedState,
            combo,
            ReadKeyComboDown(combo),
            true);
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsKeyReleased(const KeyCombo &combo)
{
    try
    {
        if (combo.IsEmpty())
            return false;

        return ReadComboEdge(
            g_comboReleasedState,
            combo,
            ReadKeyComboDown(combo),
            false);
    }
    catch (...)
    {
        return false;
    }
}

bool Keyboard::IsAnyKeyDown()
{
    try
    {
        for (int virtualKey = kMinKeyboardKey;
             virtualKey <= kMaxVirtualKey;
             ++virtualKey)
        {
            if (ReadVirtualKeyDown(virtualKey))
                return true;
        }
        return false;
    }
    catch (...)
    {
        return false;
    }
}

void Keyboard::Reset()
{
    for (int i = 0; i < 256; ++i)
    {
        g_keyPressedState[i].store(false, std::memory_order_release);
        g_keyReleasedState[i].store(false, std::memory_order_release);
    }

    std::lock_guard<std::mutex> lock(g_comboStateMutex);
    g_comboPressedState.clear();
    g_comboReleasedState.clear();
}

bool Mouse::IsButtonDown(MouseButton button)
{
    try
    {
        const int virtualButton = static_cast<int>(button);
        return IsVirtualButtonValid(virtualButton) &&
               ReadVirtualKeyDown(virtualButton);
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
        const int virtualButton = static_cast<int>(button);
        return IsVirtualButtonValid(virtualButton) &&
               !ReadVirtualKeyDown(virtualButton);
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
            ReadVirtualKeyDown(virtualButton));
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
            ReadVirtualKeyDown(virtualButton));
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
