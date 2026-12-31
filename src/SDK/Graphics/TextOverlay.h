#ifndef TEXT_OVERLAY_H
#define TEXT_OVERLAY_H

#include <cstdint>
#include <string>

/**
 * Minimal Direct2D/DirectWrite text overlay rendered over the game's
 * DirectX 11 or DirectX 12 swap chain Present call (the DirectX 12 path uses
 * D3D11On12).
 *
 * The static methods operate on a default text instance for compatibility.
 * Create TextOverlay::Text objects to draw multiple independent texts.
 *
 * The module is registered with ControlSDK through HOOK_REGISTER and does not
 * render any game text by itself.
 */
class TextOverlay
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
        void SetPosition(float x, float y);
        void SetFontSize(float fontSize);
        void SetColor(
            float red,
            float green,
            float blue,
            float alpha = 1.0f);

    private:
        friend class TextOverlay;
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
    static void SetPosition(float x, float y);
    static void SetFontSize(float fontSize);
    static void SetColor(float red, float green, float blue, float alpha = 1.0f);
};

#endif // TEXT_OVERLAY_H
