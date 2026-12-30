#ifndef TEXT_OVERLAY_H
#define TEXT_OVERLAY_H

#include <string>

/**
 * Minimal Direct2D/DirectWrite text overlay rendered over the game's
 * DirectX 11 or DirectX 12 swap chain Present call (the DirectX 12 path uses
 * D3D11On12).
 *
 * The module is registered with ControlSDK through HOOK_REGISTER and does not
 * render any game text by itself.
 */
class TextOverlay
{
public:
    // Hook module entry points used by ControlSDK/HOOK_REGISTER
    static bool InstallHooks();
    static void RemoveHooks();

    // Overlay configuration (thread-safe)
    static void SetText(const char *text);
    static void SetText(const std::string &text);
    static void SetVisible(bool visible);
    static bool IsVisible();
    static void SetPosition(float x, float y);
    static void SetFontSize(float fontSize);
    static void SetColor(float red, float green, float blue, float alpha = 1.0f);
};

#endif // TEXT_OVERLAY_H
