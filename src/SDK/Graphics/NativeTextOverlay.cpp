#include "SDK/Graphics/NativeTextOverlay.h"

#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Dumper/MemoryDumper.h"
#include "SDK/Helper/ModuleHelper.h"
#include "SDK/Hook/Hook.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>

namespace
{
    constexpr const char *kRendererModule = "renderer_rmdwin10_f.dll";

    // RVAs relative to the renderer_rmdwin10_f.dll image base (0x180000000 in Ghidra)
    constexpr std::uintptr_t kShapeEngineRenderRva = 0x224690;       // rend::ShapeEngine::render(ShapeEngine*, DrawMode)
    constexpr std::uintptr_t kShapeEngineDrawTextRva = 0x223110;     // rend::ShapeEngine::drawText(char const*)
    constexpr std::uintptr_t kShapeEngineSetColorColorRva = 0x0FEE70; // setColor(g::Color const&)
    constexpr std::uintptr_t kShapeEngineGetColorRva = 0x0FF310;     // getColor() -> Color (sret in RDX)
    constexpr std::uintptr_t kShapeEngineSetDrawModeRva = 0x0FEEC0;
    constexpr std::uintptr_t kShapeEngineGetDrawModeRva = 0x0FF360;
    constexpr std::uintptr_t kShapeEngineSetBlendModeRva = 0x0FEEF0;
    constexpr std::uintptr_t kShapeEngineGetBlendModeRva = 0x0FF390;
    constexpr std::uintptr_t kShapeEngineSetFontRva = 0x0FF040;
    constexpr std::uintptr_t kShapeEngineGetFontRva = 0x0FF4B0;
    constexpr std::uintptr_t kShapeEngineSetTextSizeRva = 0x0FF070;
    constexpr std::uintptr_t kShapeEngineGetTextSizeRva = 0x0FF4E0;
    constexpr std::uintptr_t kShapeEngineSetAspectRatioRva = 0x0FF2A0;
    constexpr std::uintptr_t kShapeEngineGetAspectRatioRva = 0x0FF540;
    constexpr std::uintptr_t kFontGetDefaultFontRva = 0x21E970;      // rend::Font::getDefaultFont()

    // Values used by the game's own UI text (rend::ProgressBar::render)
    constexpr int kUiDrawMode = 2;
    constexpr int kUiBlendMode = 3;
    constexpr int kTopLeftPivot = 3; // Pivot value decoded from drawText common impl

    using RenderFn = void (*)(void *, int);
    using SetColorFn = void (*)(void *, const void *);
    using GetColorFn = void *(*)(void *, void *);
    using SetIntFn = void (*)(void *, int);
    using GetIntFn = int (*)(void *);
    using SetFontFn = void (*)(void *, void *);
    using GetFontFn = void *(*)(void *);
    using SetFloatFn = void (*)(void *, float);
    using GetFloatFn = float (*)(void *);
    using GetDefaultFontFn = void *(*)();
    using DrawTextFn = void (*)(void *, const float *, const char *, int);

    struct ShapeEngineApi
    {
        SetColorFn setColor = nullptr;
        GetColorFn getColor = nullptr;
        SetIntFn setDrawMode = nullptr;
        GetIntFn getDrawMode = nullptr;
        SetIntFn setBlendMode = nullptr;
        GetIntFn getBlendMode = nullptr;
        SetFontFn setFont = nullptr;
        GetFontFn getFont = nullptr;
        SetFloatFn setTextSize = nullptr;
        GetFloatFn getTextSize = nullptr;
        SetFloatFn setAspectRatio = nullptr;
        GetFloatFn getAspectRatio = nullptr;
        GetDefaultFontFn getDefaultFont = nullptr;
        DrawTextFn drawText = nullptr;
    };

    struct NativeConfig
    {
        std::string text;
        bool visible = true;
        float normalizedX = 0.02f;
        float normalizedY = 0.03f;
        float fontSize = 0.02f;
        float red = 1.0f;
        float green = 1.0f;
        float blue = 1.0f;
        float alpha = 1.0f;
    };

    std::mutex g_configMutex;
    NativeConfig g_config;

    ShapeEngineApi g_api;
    Hook g_renderHook;
    std::atomic<bool> g_hooksInstalled{false};
    std::atomic<bool> g_injecting{false};
    std::atomic<bool> g_missingFontLogged{false};
    std::atomic<bool> g_missingOriginalLogged{false};

    Logger &GetNativeOverlayLogger()
    {
        static Logger logger("NativeTextOverlay");
        return logger;
    }

    bool IsFiniteFloat(float value)
    {
        return std::isfinite(value);
    }

    void *ResolveRendererRva(void *base, std::uintptr_t rva)
    {
        return reinterpret_cast<void *>(
            reinterpret_cast<std::uintptr_t>(base) + rva);
    }

    void InjectNativeText(void *engine)
    {
        NativeConfig config;
        {
            std::lock_guard<std::mutex> lock(g_configMutex);
            if (!g_config.visible || g_config.text.empty())
                return;
            config = g_config;
        }

        if (g_api.getColor == nullptr ||
            g_api.setColor == nullptr ||
            g_api.getDrawMode == nullptr ||
            g_api.setDrawMode == nullptr ||
            g_api.getBlendMode == nullptr ||
            g_api.setBlendMode == nullptr ||
            g_api.getFont == nullptr ||
            g_api.setFont == nullptr ||
            g_api.getTextSize == nullptr ||
            g_api.setTextSize == nullptr ||
            g_api.getAspectRatio == nullptr ||
            g_api.setAspectRatio == nullptr ||
            g_api.getDefaultFont == nullptr ||
            g_api.drawText == nullptr)
        {
            return;
        }

        void *font = g_api.getDefaultFont();
        if (font == nullptr)
        {
            if (!g_missingFontLogged.exchange(true))
            {
                GetNativeOverlayLogger().Warn(
                    "rend::Font::getDefaultFont returned null; native text skipped");
            }
            return;
        }

        // Save the render-thread slice state so we do not change the game's
        // subsequent draw state. getColor returns its result through RDX (sret)
        // because g::Color is a non-trivial return type in the engine ABI.
        std::uint32_t savedColor = 0;
        g_api.getColor(engine, &savedColor);
        const int savedDrawMode = g_api.getDrawMode(engine);
        const int savedBlendMode = g_api.getBlendMode(engine);
        void *savedFont = g_api.getFont(engine);
        const float savedTextSize = g_api.getTextSize(engine);
        const float savedAspectRatio = g_api.getAspectRatio(engine);

        float aspectRatio = savedAspectRatio;
        if (!IsFiniteFloat(aspectRatio) || aspectRatio <= 0.0f)
            aspectRatio = 16.0f / 9.0f;

        auto clampUnit = [](float value) -> std::uint32_t
        {
            if (value < 0.0f)
                value = 0.0f;
            else if (value > 1.0f)
                value = 1.0f;
            return static_cast<std::uint32_t>(value * 255.0f) & 0xFFu;
        };

        // g::Color stores bytes in B, G, R, A order (same packing as setColor(Vector4)).
        const std::uint32_t red = clampUnit(config.red);
        const std::uint32_t green = clampUnit(config.green);
        const std::uint32_t blue = clampUnit(config.blue);
        const std::uint32_t alpha = clampUnit(config.alpha);
        const std::uint32_t packedColor =
            blue | (green << 8) | (red << 16) | (alpha << 24);

        g_api.setAspectRatio(engine, aspectRatio);
        g_api.setDrawMode(engine, kUiDrawMode);
        g_api.setBlendMode(engine, kUiBlendMode);
        g_api.setFont(engine, font);
        g_api.setTextSize(engine, config.fontSize);
        g_api.setColor(engine, &packedColor);

        const float position[2] = {config.normalizedX, config.normalizedY};
        g_api.drawText(engine, position, config.text.c_str(), kTopLeftPivot);

        // Restore the original slice state.
        g_api.setColor(engine, &savedColor);
        g_api.setDrawMode(engine, savedDrawMode);
        g_api.setBlendMode(engine, savedBlendMode);
        g_api.setFont(engine, savedFont);
        g_api.setTextSize(engine, savedTextSize);
        g_api.setAspectRatio(engine, savedAspectRatio);
    }

    void Detour_ShapeEngineRender(void *engine, int drawMode)
    {
        if (engine != nullptr &&
            drawMode == kUiDrawMode &&
            !g_injecting.exchange(true))
        {
            try
            {
                InjectNativeText(engine);
            }
            catch (...)
            {
                // Never let an overlay failure interrupt the game's render pass.
            }
            g_injecting.store(false);
        }

        const auto original = g_renderHook.GetOriginal<RenderFn>();
        if (original != nullptr)
        {
            original(engine, drawMode);
            return;
        }

        if (!g_missingOriginalLogged.exchange(true))
        {
            GetNativeOverlayLogger().Error(
                "ShapeEngine::render original trampoline is null");
        }
    }
}

bool NativeTextOverlay::InstallHooks()
{
    if (g_renderHook.IsCreated())
        return true;

    Logger &logger = GetNativeOverlayLogger();

    void *base = ModuleHelper::GetModuleBase(kRendererModule);
    if (base == nullptr)
    {
        // Optional module: the renderer may not be loaded yet. Keep the SDK
        // initialization successful and leave native text disabled.
        logger.Warn(
            "Module %s is not loaded; native text overlay is disabled",
            kRendererModule);
        return true;
    }

    void *target = ResolveRendererRva(base, kShapeEngineRenderRva);
    if (target == nullptr || !MemoryDumper::IsReadable(target, 1))
    {
        logger.Warn(
            "Could not resolve rend::ShapeEngine::render at %p; native text overlay is disabled",
            target);
        return true;
    }

    ShapeEngineApi api;
    api.setColor = reinterpret_cast<SetColorFn>(
        ResolveRendererRva(base, kShapeEngineSetColorColorRva));
    api.getColor = reinterpret_cast<GetColorFn>(
        ResolveRendererRva(base, kShapeEngineGetColorRva));
    api.setDrawMode = reinterpret_cast<SetIntFn>(
        ResolveRendererRva(base, kShapeEngineSetDrawModeRva));
    api.getDrawMode = reinterpret_cast<GetIntFn>(
        ResolveRendererRva(base, kShapeEngineGetDrawModeRva));
    api.setBlendMode = reinterpret_cast<SetIntFn>(
        ResolveRendererRva(base, kShapeEngineSetBlendModeRva));
    api.getBlendMode = reinterpret_cast<GetIntFn>(
        ResolveRendererRva(base, kShapeEngineGetBlendModeRva));
    api.setFont = reinterpret_cast<SetFontFn>(
        ResolveRendererRva(base, kShapeEngineSetFontRva));
    api.getFont = reinterpret_cast<GetFontFn>(
        ResolveRendererRva(base, kShapeEngineGetFontRva));
    api.setTextSize = reinterpret_cast<SetFloatFn>(
        ResolveRendererRva(base, kShapeEngineSetTextSizeRva));
    api.getTextSize = reinterpret_cast<GetFloatFn>(
        ResolveRendererRva(base, kShapeEngineGetTextSizeRva));
    api.setAspectRatio = reinterpret_cast<SetFloatFn>(
        ResolveRendererRva(base, kShapeEngineSetAspectRatioRva));
    api.getAspectRatio = reinterpret_cast<GetFloatFn>(
        ResolveRendererRva(base, kShapeEngineGetAspectRatioRva));
    api.getDefaultFont = reinterpret_cast<GetDefaultFontFn>(
        ResolveRendererRva(base, kFontGetDefaultFontRva));
    api.drawText = reinterpret_cast<DrawTextFn>(
        ResolveRendererRva(base, kShapeEngineDrawTextRva));

    if (!g_renderHook.CreateAndEnable(
            target,
            reinterpret_cast<void *>(&Detour_ShapeEngineRender)))
    {
        logger.Error(
            "Failed to hook rend::ShapeEngine::render at %p: %s; native text overlay is disabled",
            target,
            g_renderHook.GetLastStatusString());
        // Keep this optional module non-fatal so other SDK hooks still load.
        return true;
    }

    g_api = api;
    g_hooksInstalled.store(true);
    logger.Info(
        "Native text overlay hook installed; ShapeEngine::render hooked at %p (experimental)",
        target);
    return true;
}

void NativeTextOverlay::RemoveHooks()
{
    g_renderHook.Remove();
    g_api = ShapeEngineApi{};
    g_hooksInstalled.store(false);
    GetNativeOverlayLogger().Info("Native text overlay hooks removed");
}

void NativeTextOverlay::SetText(const char *text)
{
    try
    {
        std::string value = text != nullptr ? text : "";
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config.text = std::move(value);
    }
    catch (...)
    {
    }
}

void NativeTextOverlay::SetText(const std::string &text)
{
    SetText(text.c_str());
}

void NativeTextOverlay::SetVisible(bool visible)
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.visible = visible;
}

bool NativeTextOverlay::IsVisible()
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    return g_config.visible;
}

void NativeTextOverlay::SetPosition(float normalizedX, float normalizedY)
{
    if (!IsFiniteFloat(normalizedX) || !IsFiniteFloat(normalizedY))
        return;

    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.normalizedX = normalizedX;
    g_config.normalizedY = normalizedY;
}

void NativeTextOverlay::SetFontSize(float normalizedFontSize)
{
    if (!IsFiniteFloat(normalizedFontSize) || normalizedFontSize <= 0.0f)
        return;

    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.fontSize = normalizedFontSize;
}

void NativeTextOverlay::SetColor(
    float red,
    float green,
    float blue,
    float alpha)
{
    if (!IsFiniteFloat(red) ||
        !IsFiniteFloat(green) ||
        !IsFiniteFloat(blue) ||
        !IsFiniteFloat(alpha))
    {
        return;
    }

    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.red = red < 0.0f ? 0.0f : (red > 1.0f ? 1.0f : red);
    g_config.green = green < 0.0f ? 0.0f : (green > 1.0f ? 1.0f : green);
    g_config.blue = blue < 0.0f ? 0.0f : (blue > 1.0f ? 1.0f : blue);
    g_config.alpha = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
}

// Registration lives with the module itself.
HOOK_REGISTER(NativeTextOverlay)
