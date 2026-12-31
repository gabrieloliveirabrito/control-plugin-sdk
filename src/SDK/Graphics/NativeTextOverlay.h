#ifndef NATIVE_TEXT_OVERLAY_H
#define NATIVE_TEXT_OVERLAY_H

#include <cstdint>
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
 * The static methods operate on a default text instance for compatibility.
 * Create NativeTextOverlay::Text objects to draw multiple independent texts.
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
    class Text
    {
    public:
        Text();
        ~Text();
        Text(const Text &) = delete;
        Text &operator=(const Text &) = delete;
        Text(Text &&other) noexcept;
        Text &operator=(Text &&other) noexcept;

        bool IsValid() const { return m_id != 0; }
        void SetText(const char *text);
        void SetText(const std::string &text);
        void SetVisible(bool visible);
        bool IsVisible() const;
        void SetPosition(float normalizedX, float normalizedY);
        void SetFontSize(float normalizedFontSize);
        void SetColor(
            float red,
            float green,
            float blue,
            float alpha = 1.0f);

    private:
        friend class NativeTextOverlay;
        explicit Text(std::uint64_t id);
        std::uint64_t m_id = 0;
    };

    // Hook module entry points used by ControlSDK/HOOK_REGISTER
    static bool InstallHooks();
    static void RemoveHooks();

    // Default text instance configuration (thread-safe)
    static void SetText(const char *text);
    static void SetText(const std::string &text);
    static void SetVisible(bool visible);
    static bool IsVisible();
    static void SetPosition(float normalizedX, float normalizedY);
    static void SetFontSize(float normalizedFontSize);
    static void SetColor(float red, float green, float blue, float alpha = 1.0f);
};

#endif // NATIVE_TEXT_OVERLAY_H
