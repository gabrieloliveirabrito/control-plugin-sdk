#ifndef INPUT_H
#define INPUT_H

#include <windows.h>

#include <cstddef>
#include <cstdint>

/**
 * Virtual key codes usable with Keyboard.
 * Values match the Win32 VK_* constants.
 */
enum class Key : int
{
    Unknown = 0,

    Backspace = VK_BACK,
    Tab = VK_TAB,
    Enter = VK_RETURN,
    Shift = VK_SHIFT,
    Control = VK_CONTROL,
    Ctrl = VK_CONTROL,
    Alt = VK_MENU,
    Pause = VK_PAUSE,
    CapsLock = VK_CAPITAL,
    Escape = VK_ESCAPE,
    Space = VK_SPACE,

    PageUp = VK_PRIOR,
    PageDown = VK_NEXT,
    End = VK_END,
    Home = VK_HOME,
    Left = VK_LEFT,
    Up = VK_UP,
    Right = VK_RIGHT,
    Down = VK_DOWN,
    Select = VK_SELECT,
    PrintScreen = VK_SNAPSHOT,
    Execute = VK_EXECUTE,
    Insert = VK_INSERT,
    Delete = VK_DELETE,
    Help = VK_HELP,

    D0 = 0x30,
    D1 = 0x31,
    D2 = 0x32,
    D3 = 0x33,
    D4 = 0x34,
    D5 = 0x35,
    D6 = 0x36,
    D7 = 0x37,
    D8 = 0x38,
    D9 = 0x39,

    A = 0x41,
    B = 0x42,
    C = 0x43,
    D = 0x44,
    E = 0x45,
    F = 0x46,
    G = 0x47,
    H = 0x48,
    I = 0x49,
    J = 0x4A,
    K = 0x4B,
    L = 0x4C,
    M = 0x4D,
    N = 0x4E,
    O = 0x4F,
    P = 0x50,
    Q = 0x51,
    R = 0x52,
    S = 0x53,
    T = 0x54,
    U = 0x55,
    V = 0x56,
    W = 0x57,
    X = 0x58,
    Y = 0x59,
    Z = 0x5A,

    Numpad0 = VK_NUMPAD0,
    Numpad1 = VK_NUMPAD1,
    Numpad2 = VK_NUMPAD2,
    Numpad3 = VK_NUMPAD3,
    Numpad4 = VK_NUMPAD4,
    Numpad5 = VK_NUMPAD5,
    Numpad6 = VK_NUMPAD6,
    Numpad7 = VK_NUMPAD7,
    Numpad8 = VK_NUMPAD8,
    Numpad9 = VK_NUMPAD9,
    Multiply = VK_MULTIPLY,
    Add = VK_ADD,
    Separator = VK_SEPARATOR,
    Subtract = VK_SUBTRACT,
    Decimal = VK_DECIMAL,
    Divide = VK_DIVIDE,

    F1 = VK_F1,
    F2 = VK_F2,
    F3 = VK_F3,
    F4 = VK_F4,
    F5 = VK_F5,
    F6 = VK_F6,
    F7 = VK_F7,
    F8 = VK_F8,
    F9 = VK_F9,
    F10 = VK_F10,
    F11 = VK_F11,
    F12 = VK_F12,
    F13 = VK_F13,
    F14 = VK_F14,
    F15 = VK_F15,
    F16 = VK_F16,
    F17 = VK_F17,
    F18 = VK_F18,
    F19 = VK_F19,
    F20 = VK_F20,
    F21 = VK_F21,
    F22 = VK_F22,
    F23 = VK_F23,
    F24 = VK_F24,

    NumLock = VK_NUMLOCK,
    ScrollLock = VK_SCROLL,

    LeftShift = VK_LSHIFT,
    RightShift = VK_RSHIFT,
    LeftControl = VK_LCONTROL,
    RightControl = VK_RCONTROL,
    LeftAlt = VK_LMENU,
    RightAlt = VK_RMENU,
    LeftWindows = VK_LWIN,
    RightWindows = VK_RWIN,

    Semicolon = VK_OEM_1,
    Plus = VK_OEM_PLUS,
    Comma = VK_OEM_COMMA,
    Minus = VK_OEM_MINUS,
    Period = VK_OEM_PERIOD,
    Slash = VK_OEM_2,
    Tilde = VK_OEM_3,
    LeftBracket = VK_OEM_4,
    Backslash = VK_OEM_5,
    RightBracket = VK_OEM_6,
    Quote = VK_OEM_7,
    Oem8 = VK_OEM_8,
    Oem102 = VK_OEM_102,
};

/**
 * Set of keys that can be combined with operator|, e.g.
 * (Key::Ctrl | Key::F8) or (Key::Ctrl | Key::Shift | Key::F8).
 * Move/Release API calls that take a single Key are also available for combos.
 */
class KeyCombo
{
public:
    constexpr KeyCombo() : words_{0, 0, 0, 0} {}

    constexpr explicit KeyCombo(Key key) : words_{0, 0, 0, 0}
    {
        Add(key);
    }

    constexpr KeyCombo operator|(Key key) const
    {
        KeyCombo result = *this;
        result.Add(key);
        return result;
    }

    constexpr KeyCombo operator|(const KeyCombo &other) const
    {
        KeyCombo result;
        for (int i = 0; i < 4; ++i)
            result.words_[i] = words_[i] | other.words_[i];
        return result;
    }

    constexpr bool Contains(Key key) const
    {
        const int value = static_cast<int>(key);
        if (value <= 0 || value > 0xFE)
            return false;
        return (words_[value / 64] &
                (static_cast<std::uint64_t>(1) << (value % 64))) != 0;
    }

    constexpr bool IsEmpty() const
    {
        return (words_[0] | words_[1] | words_[2] | words_[3]) == 0;
    }

    constexpr bool operator==(const KeyCombo &other) const
    {
        return words_[0] == other.words_[0] &&
               words_[1] == other.words_[1] &&
               words_[2] == other.words_[2] &&
               words_[3] == other.words_[3];
    }

    constexpr bool operator!=(const KeyCombo &other) const
    {
        return !(*this == other);
    }

    constexpr bool operator<(const KeyCombo &other) const
    {
        for (int i = 0; i < 4; ++i)
        {
            if (words_[i] != other.words_[i])
                return words_[i] < other.words_[i];
        }
        return false;
    }

private:
    std::uint64_t words_[4];

    constexpr void Add(Key key)
    {
        const int value = static_cast<int>(key);
        if (value <= 0 || value > 0xFE)
            return;
        words_[value / 64] |= static_cast<std::uint64_t>(1) << (value % 64);
    }
};

constexpr KeyCombo operator|(Key left, Key right)
{
    return KeyCombo(left) | right;
}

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
 * Polling keyboard state backed by GetAsyncKeyState.
 *
 * IsKeyDown/IsKeyUp query the current hardware state directly.
 * IsKeyPressed/IsKeyReleased perform edge detection against the previous
 * call for that key; call them once per frame for accurate edges.
 */
class Keyboard
{
public:
    static bool IsKeyDown(Key key);
    static bool IsKeyUp(Key key);

    /** True only on the frame the key transitions from up to down. */
    static bool IsKeyPressed(Key key);

    /** True only on the frame the key transitions from down to up. */
    static bool IsKeyReleased(Key key);

    /** True if any keyboard key is currently down. */
    static bool IsAnyKeyDown();

    /** True when every key in the combo is currently down. */
    static bool IsKeyDown(const KeyCombo &combo);
    static bool IsKeyUp(const KeyCombo &combo);

    /** True only when the combo transitions from not-all-down to all-down. */
    static bool IsKeyPressed(const KeyCombo &combo);
    static bool IsKeyReleased(const KeyCombo &combo);

    /** Resets the edge-detection state for every key and combo. */
    static void Reset();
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

#endif // INPUT_H
