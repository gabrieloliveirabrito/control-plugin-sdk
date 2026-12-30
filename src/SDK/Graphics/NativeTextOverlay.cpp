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
    struct RendererVariant
    {
        const char *moduleName;
        // RVAs relative to the module image base (0x180000000 in Ghidra)
        std::uintptr_t shapeEngineRenderRva;
        std::uintptr_t shapeEngineDrawTextRva;
        std::uintptr_t shapeEngineSetColorColorRva;
        std::uintptr_t shapeEngineGetColorRva;
        std::uintptr_t shapeEngineSetDrawModeRva;
        std::uintptr_t shapeEngineGetDrawModeRva;
        std::uintptr_t shapeEngineSetBlendModeRva;
        std::uintptr_t shapeEngineGetBlendModeRva;
        std::uintptr_t shapeEngineSetFontRva;
        std::uintptr_t shapeEngineGetFontRva;
        std::uintptr_t shapeEngineSetTextSizeRva;
        std::uintptr_t shapeEngineGetTextSizeRva;
        std::uintptr_t shapeEngineSetAspectRatioRva;
        std::uintptr_t shapeEngineGetAspectRatioRva;
        std::uintptr_t fontGetDefaultFontRva;
    };

    // Verified against Ghidra for both runtime variants. Addresses are not
    // uniformly shifted between win10 (DX12) and win7 (DX11).
    constexpr RendererVariant kRendererVariants[] = {
        {
            "renderer_rmdwin10_f.dll",
            0x224690, // rend::ShapeEngine::render
            0x223110, // rend::ShapeEngine::drawText
            0x0FEE70, // rend::ShapeEngine::setColor
            0x0FF310, // rend::ShapeEngine::getColor
            0x0FEEC0, // rend::ShapeEngine::setDrawMode
            0x0FF360, // rend::ShapeEngine::getDrawMode
            0x0FEEF0, // rend::ShapeEngine::setBlendMode
            0x0FF390, // rend::ShapeEngine::getBlendMode
            0x0FF040, // rend::ShapeEngine::setFont
            0x0FF4B0, // rend::ShapeEngine::getFont
            0x0FF070, // rend::ShapeEngine::setTextSize
            0x0FF4E0, // rend::ShapeEngine::getTextSize
            0x0FF2A0, // rend::ShapeEngine::setAspectRatio
            0x0FF540, // rend::ShapeEngine::getAspectRatio
            0x21E970, // rend::Font::getDefaultFont
        },
        {
            "renderer_rmdwin7_f.dll",
            0x20ACD0, // rend::ShapeEngine::render
            0x209750, // rend::ShapeEngine::drawText
            0x0F1F30, // rend::ShapeEngine::setColor
            0x0F23D0, // rend::ShapeEngine::getColor
            0x0F1F80, // rend::ShapeEngine::setDrawMode
            0x0F2420, // rend::ShapeEngine::getDrawMode
            0x0F1FB0, // rend::ShapeEngine::setBlendMode
            0x0F2450, // rend::ShapeEngine::getBlendMode
            0x0F2100, // rend::ShapeEngine::setFont
            0x0F2570, // rend::ShapeEngine::getFont
            0x0F2130, // rend::ShapeEngine::setTextSize
            0x0F25A0, // rend::ShapeEngine::getTextSize
            0x0F2360, // rend::ShapeEngine::setAspectRatio
            0x0F2600, // rend::ShapeEngine::getAspectRatio
            0x204FB0, // rend::Font::getDefaultFont
        },
    };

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

    const RendererVariant *variant = nullptr;
    void *base = nullptr;
    for (const RendererVariant &candidate : kRendererVariants)
    {
        base = ModuleHelper::GetModuleBase(candidate.moduleName);
        if (base != nullptr)
        {
            variant = &candidate;
            break;
        }
    }

    if (variant == nullptr || base == nullptr)
    {
        // Optional module: the renderer may not be loaded yet. Keep the SDK
        // initialization successful and leave native text disabled.
        logger.Warn(
            "No supported renderer module (%s or %s) is loaded; native text overlay is disabled",
            kRendererVariants[0].moduleName,
            kRendererVariants[1].moduleName);
        return true;
    }

    void *target = ResolveRendererRva(base, variant->shapeEngineRenderRva);
    if (target == nullptr || !MemoryDumper::IsReadable(target, 1))
    {
        logger.Warn(
            "Could not resolve rend::ShapeEngine::render at %p; native text overlay is disabled",
            target);
        return true;
    }

    ShapeEngineApi api;
    api.setColor = reinterpret_cast<SetColorFn>(
        ResolveRendererRva(base, variant->shapeEngineSetColorColorRva));
    api.getColor = reinterpret_cast<GetColorFn>(
        ResolveRendererRva(base, variant->shapeEngineGetColorRva));
    api.setDrawMode = reinterpret_cast<SetIntFn>(
        ResolveRendererRva(base, variant->shapeEngineSetDrawModeRva));
    api.getDrawMode = reinterpret_cast<GetIntFn>(
        ResolveRendererRva(base, variant->shapeEngineGetDrawModeRva));
    api.setBlendMode = reinterpret_cast<SetIntFn>(
        ResolveRendererRva(base, variant->shapeEngineSetBlendModeRva));
    api.getBlendMode = reinterpret_cast<GetIntFn>(
        ResolveRendererRva(base, variant->shapeEngineGetBlendModeRva));
    api.setFont = reinterpret_cast<SetFontFn>(
        ResolveRendererRva(base, variant->shapeEngineSetFontRva));
    api.getFont = reinterpret_cast<GetFontFn>(
        ResolveRendererRva(base, variant->shapeEngineGetFontRva));
    api.setTextSize = reinterpret_cast<SetFloatFn>(
        ResolveRendererRva(base, variant->shapeEngineSetTextSizeRva));
    api.getTextSize = reinterpret_cast<GetFloatFn>(
        ResolveRendererRva(base, variant->shapeEngineGetTextSizeRva));
    api.setAspectRatio = reinterpret_cast<SetFloatFn>(
        ResolveRendererRva(base, variant->shapeEngineSetAspectRatioRva));
    api.getAspectRatio = reinterpret_cast<GetFloatFn>(
        ResolveRendererRva(base, variant->shapeEngineGetAspectRatioRva));
    api.getDefaultFont = reinterpret_cast<GetDefaultFontFn>(
        ResolveRendererRva(base, variant->fontGetDefaultFontRva));
    api.drawText = reinterpret_cast<DrawTextFn>(
        ResolveRendererRva(base, variant->shapeEngineDrawTextRva));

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
        "Native text overlay hook installed using %s; ShapeEngine::render hooked at %p (experimental)",
        variant->moduleName,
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
