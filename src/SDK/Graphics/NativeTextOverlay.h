#ifndef NATIVE_TEXT_OVERLAY_H
#define NATIVE_TEXT_OVERLAY_H

#include <string>

/**
 * Experimental text overlay drawn through the game's native SDF renderer
 * (rend::ShapeEngine from renderer_rmdwin10_f.dll).
 *
 * The module hooks rend::ShapeEngine::render and, on the UI draw pass
 * (DrawMode == 2), enqueues its own text commands before the original render
 * call. Coordinates are viewport-normalized: x and y are in the 0..1 range and
 * fontSize is a fraction of the viewport height (the game uses 0.02 for its
 * own progress bar labels).
 *
 * Because this relies on undocumented renderer internals, installation is
 * optional: if renderer_rmdwin10_f.dll is not loaded yet or the hook cannot be
 * installed, the module logs a warning and leaves the rest of the SDK working.
 *
 * The module is registered with ControlSDK through HOOK_REGISTER.
 */
class NativeTextOverlay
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
    static void SetPosition(float normalizedX, float normalizedY);
    static void SetFontSize(float normalizedFontSize);
    static void SetColor(float red, float green, float blue, float alpha = 1.0f);
};

#endif // NATIVE_TEXT_OVERLAY_H
