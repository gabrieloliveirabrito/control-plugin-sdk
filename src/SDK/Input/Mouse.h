#ifndef MOUSE_H
#define MOUSE_H

#include <windows.h>

/**
 * Mouse buttons usable with Mouse.
 */
enum class MouseButton : int
{
    Left = VK_LBUTTON,
    Right = VK_RBUTTON,
    Middle = VK_MBUTTON,
    X1 = VK_XBUTTON1,
    X2 = VK_XBUTTON2,
};

/**
 * Polling mouse state backed by GetAsyncKeyState/GetCursorPos.
 *
 * Note: GetCursorPos reports the desktop cursor. In games that capture/lock
 * the cursor (or under gamescope/Wine), it may not reflect relative aim
 * movement. Camera/look delta requires reading the game's own input path.
 */
class Mouse
{
public:
    static bool IsButtonDown(MouseButton button);
    static bool IsButtonUp(MouseButton button);

    /** True only on the frame the button transitions from up to down. */
    static bool IsButtonPressed(MouseButton button);

    /** True only on the frame the button transitions from down to up. */
    static bool IsButtonReleased(MouseButton button);

    /** Reads the current desktop cursor position in pixels. */
    static bool GetPosition(int &x, int &y);

    /**
     * Reads the cursor delta since the previous call (pixels).
     * Returns false if the cursor could not be read.
     */
    static bool GetPositionDelta(int &deltaX, int &deltaY);

    /** Resets button edge state and the delta baseline. */
    static void Reset();
};

#endif // MOUSE_H
