#include "SDK/Graphics/TextOverlay.h"

#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Hook/Hook.h"

#include <windows.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <d3d11.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dwrite.h>
#include <dxgi.h>
#include <dxgi1_4.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace
{
    constexpr UINT kMaxDx12Frames = 8;
    constexpr UINT kMaxDx12TextItems = 64;
    constexpr UINT kInvalidSrvSlot = 0xFFFFFFFFu;

    struct OverlayConfig
    {
        std::wstring text;
        bool visible = true;
        float x = 20.0f;
        float y = 20.0f;
        float fontSize = 24.0f;
        float red = 1.0f;
        float green = 1.0f;
        float blue = 1.0f;
        float alpha = 1.0f;
    };

    struct OverlayItem
    {
        std::uint64_t id = 0;
        OverlayConfig config;
    };

    struct OverlayConstants
    {
        float rect[4];
        float color[4];
        float viewport[4];
    };

    struct Dx12Frame
    {
        ID3D12Resource *resource = nullptr;
        ID3D12CommandAllocator *commandAllocator = nullptr;
        UINT64 fenceValue = 0;
    };

    struct Dx12TextEntry
    {
        ID3D12Resource *texture = nullptr;
        ID3D12Resource *upload = nullptr;
        UINT width = 0;
        UINT height = 0;
        UINT uploadRowPitch = 0;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
        UINT srvSlot = kInvalidSrvSlot;
        std::wstring cachedText;
        float cachedFontSize = 0.0f;
        bool dirty = true;
    };

    struct Dx12Backend
    {
        ID3D12Device *device = nullptr;
        ID3D12CommandQueue *queue = nullptr;
        bool ownsQueue = false;
        ID3D12GraphicsCommandList *commandList = nullptr;
        ID3D12Fence *fence = nullptr;
        HANDLE fenceEvent = nullptr;
        UINT64 nextFenceValue = 0;
        ID3D12RootSignature *rootSignature = nullptr;
        ID3D12PipelineState *pipelineState = nullptr;
        ID3D12DescriptorHeap *rtvHeap = nullptr;
        UINT rtvDescriptorSize = 0;
        ID3D12DescriptorHeap *srvHeap = nullptr;
        UINT srvDescriptorSize = 0;
        D3D12_CPU_DESCRIPTOR_HANDLE srvCpuHandle{};
        D3D12_GPU_DESCRIPTOR_HANDLE srvGpuHandle{};

        std::map<std::uint64_t, Dx12TextEntry> textEntries;

        UINT bufferWidth = 0;
        UINT bufferHeight = 0;
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
        Dx12Frame frames[kMaxDx12Frames];
    };

    struct Dx11TextEntry
    {
        ID3D11Texture2D *texture = nullptr;
        ID3D11ShaderResourceView *srv = nullptr;
        UINT width = 0;
        UINT height = 0;
        std::wstring cachedText;
        float cachedFontSize = 0.0f;
        bool dirty = true;
    };

    struct Dx11Backend
    {
        ID3D11Device *device = nullptr;
        ID3D11DeviceContext *context = nullptr;
        ID3D11VertexShader *vertexShader = nullptr;
        ID3D11PixelShader *pixelShader = nullptr;
        ID3D11BlendState *blendState = nullptr;
        ID3D11RasterizerState *rasterizerState = nullptr;
        ID3D11DepthStencilState *depthStencilState = nullptr;
        ID3D11SamplerState *samplerState = nullptr;
        ID3D11Buffer *constantBuffer = nullptr;
        std::map<std::uint64_t, Dx11TextEntry> textEntries;
        ID3D11RenderTargetView *rtv = nullptr;
        UINT bufferWidth = 0;
        UINT bufferHeight = 0;
    };

    struct OverlayRenderer
    {
        ID2D1Factory1 *d2dFactory = nullptr;
        IDWriteFactory *dwriteFactory = nullptr;
        IDWriteTextFormat *textFormat = nullptr;
        ID2D1RenderTarget *dx11Target = nullptr;
        IDXGISwapChain *swapChain = nullptr;
        bool swapChainIsDx12 = false;
        bool dx11PureActive = false;
        Dx12Backend dx12;
        Dx11Backend dx11;
        float textFormatSize = 0.0f;
        DXGI_FORMAT swapChainFormat = DXGI_FORMAT_UNKNOWN;
        bool unsupportedSwapChainLogged = false;
        bool factoryErrorLogged = false;
        bool dx12BackendErrorLogged = false;
        bool dx11BackendErrorLogged = false;
        bool dx11TargetErrorLogged = false;
        bool backendLogged = false;
        bool frameInfoLogged = false;
        bool drawResultLogged = false;
        bool textFormatErrorLogged = false;
        bool drawErrorLogged = false;
        bool fontLogged = false;
        bool dx12TextLimitLogged = false;
    };

    struct DummySwapChain
    {
        IDXGISwapChain *swapChain = nullptr;
        ID3D11Device *device = nullptr;
        ID3D11DeviceContext *context = nullptr;
        HWND window = nullptr;
        HINSTANCE instance = nullptr;
    };

    using PresentFn = HRESULT(WINAPI *)(IDXGISwapChain *, UINT, UINT);
    using ResizeBuffersFn = HRESULT(WINAPI *)(
        IDXGISwapChain *,
        UINT,
        UINT,
        UINT,
        DXGI_FORMAT,
        UINT);
    using Present1Fn = HRESULT(STDMETHODCALLTYPE *)(
        IDXGISwapChain1 *,
        UINT,
        UINT,
        const DXGI_PRESENT_PARAMETERS *);
    using ResizeBuffers1Fn = HRESULT(STDMETHODCALLTYPE *)(
        IDXGISwapChain3 *,
        UINT,
        UINT,
        UINT,
        DXGI_FORMAT,
        UINT,
        const UINT *,
        IUnknown *const *);
    using ExecuteCommandListsFn = void(STDMETHODCALLTYPE *)(
        ID3D12CommandQueue *,
        UINT,
        ID3D12CommandList *const *);

    struct OverlayRegistry
    {
        std::mutex mutex;
        std::map<std::uint64_t, OverlayConfig> items;
        std::uint64_t nextId = 1;

        OverlayRegistry()
        {
            // Id 0 is the default text used by the legacy static API.
            items.emplace(0, OverlayConfig{});
        }
    };

    OverlayRegistry &GetRegistry()
    {
        static OverlayRegistry registry;
        return registry;
    }

    // Renderer state is only touched from the swap chain Present/resize thread
    OverlayRenderer g_renderer;

    Hook g_presentHook;
    Hook g_present1Hook;
    Hook g_resizeBuffersHook;
    Hook g_resizeBuffers1Hook;
    Hook g_executeCommandListsHook;
    std::atomic<bool> g_hooksInstalled{false};
    std::atomic<bool> g_presentSeen{false};
    std::atomic<bool> g_present1Seen{false};

    // Most recent direct D3D12 command queue observed in the process.
    // D3D11On12 shares it so overlay rendering is ordered after the game's
    // frame commands and before the swap chain Present call.
    std::mutex g_capturedQueueMutex;
    ID3D12CommandQueue *g_capturedCommandQueue = nullptr;
    std::atomic<ID3D12CommandQueue *> g_capturedQueueFast{nullptr};

    Logger &GetOverlayLogger()
    {
        static Logger logger("TextOverlay");
        return logger;
    }

    template <typename T>
    void SafeRelease(T *&object)
    {
        if (object != nullptr)
        {
            object->Release();
            object = nullptr;
        }
    }

    bool IsFiniteFloat(float value)
    {
        return std::isfinite(value);
    }

    std::wstring Utf8ToWide(const char *text)
    {
        if (text == nullptr || text[0] == '\0')
            return std::wstring();

        const int length =
            MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        if (length <= 1)
            return std::wstring();

        std::wstring result(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(
            CP_UTF8,
            0,
            text,
            -1,
            result.data(),
            length);
        result.pop_back(); // Remove the trailing null terminator
        return result;
    }

    std::string WideToUtf8(const wchar_t *text)
    {
        if (text == nullptr || text[0] == L'\0')
            return std::string();

        const int length = WideCharToMultiByte(
            CP_UTF8,
            0,
            text,
            -1,
            nullptr,
            0,
            nullptr,
            nullptr);
        if (length <= 1)
            return std::string();

        std::string result(static_cast<std::size_t>(length), '\0');
        WideCharToMultiByte(
            CP_UTF8,
            0,
            text,
            -1,
            result.data(),
            length,
            nullptr,
            nullptr);
        result.pop_back();
        return result;
    }

    std::uint64_t CreateTextConfig()
    {
        try
        {
            OverlayRegistry &registry = GetRegistry();
            std::lock_guard<std::mutex> lock(registry.mutex);
            const std::uint64_t id = registry.nextId++;
            registry.items.emplace(id, OverlayConfig{});
            return id;
        }
        catch (...)
        {
            return 0;
        }
    }

    void DestroyTextConfig(std::uint64_t id)
    {
        if (id == 0)
            return;

        try
        {
            OverlayRegistry &registry = GetRegistry();
            std::lock_guard<std::mutex> lock(registry.mutex);
            registry.items.erase(id);
        }
        catch (...)
        {
        }
    }

    void SetConfigText(std::uint64_t id, const char *text)
    {
        try
        {
            std::wstring wideText = Utf8ToWide(text);
            OverlayRegistry &registry = GetRegistry();
            std::lock_guard<std::mutex> lock(registry.mutex);
            auto it = registry.items.find(id);
            if (it != registry.items.end())
                it->second.text = std::move(wideText);
        }
        catch (...)
        {
        }
    }

    void SetConfigVisible(std::uint64_t id, bool visible)
    {
        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto it = registry.items.find(id);
        if (it != registry.items.end())
            it->second.visible = visible;
    }

    bool GetConfigVisible(std::uint64_t id)
    {
        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto it = registry.items.find(id);
        return it != registry.items.end() && it->second.visible;
    }

    bool SetConfigPosition(std::uint64_t id, float x, float y)
    {
        if (!IsFiniteFloat(x) || !IsFiniteFloat(y))
            return false;

        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto it = registry.items.find(id);
        if (it == registry.items.end())
            return false;

        it->second.x = x;
        it->second.y = y;
        return true;
    }

    bool SetConfigFontSize(std::uint64_t id, float fontSize)
    {
        if (!IsFiniteFloat(fontSize) || fontSize < 1.0f)
            return false;

        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto it = registry.items.find(id);
        if (it == registry.items.end())
            return false;

        it->second.fontSize = fontSize;
        return true;
    }

    bool SetConfigColor(
        std::uint64_t id,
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
            return false;
        }

        auto clampUnit = [](float value) -> float
        {
            return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
        };

        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto it = registry.items.find(id);
        if (it == registry.items.end())
            return false;

        it->second.red = clampUnit(red);
        it->second.green = clampUnit(green);
        it->second.blue = clampUnit(blue);
        it->second.alpha = clampUnit(alpha);
        return true;
    }

    std::vector<OverlayItem> SnapshotVisibleItems()
    {
        std::vector<OverlayItem> items;
        OverlayRegistry &registry = GetRegistry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        for (const auto &entry : registry.items)
        {
            if (!entry.second.visible || entry.second.text.empty())
                continue;
            OverlayItem item;
            item.id = entry.first;
            item.config = entry.second;
            items.push_back(std::move(item));
        }
        return items;
    }

    ID3D12CommandQueue *AcquireCapturedQueue()
    {
        std::lock_guard<std::mutex> lock(g_capturedQueueMutex);
        if (g_capturedCommandQueue != nullptr)
            g_capturedCommandQueue->AddRef();
        return g_capturedCommandQueue;
    }

    void ReleaseCapturedQueue()
    {
        ID3D12CommandQueue *captured = nullptr;
        {
            std::lock_guard<std::mutex> lock(g_capturedQueueMutex);
            captured = g_capturedCommandQueue;
            g_capturedCommandQueue = nullptr;
            g_capturedQueueFast.store(nullptr, std::memory_order_release);
        }
        SafeRelease(captured);
    }

    void UpdateCapturedQueue(ID3D12CommandQueue *queue)
    {
        if (queue == nullptr)
            return;

        if (g_capturedQueueFast.load(std::memory_order_acquire) == queue)
            return;

        const D3D12_COMMAND_QUEUE_DESC description = queue->GetDesc();
        if (description.Type != D3D12_COMMAND_LIST_TYPE_DIRECT)
            return;

        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(g_capturedQueueMutex);
            if (g_capturedCommandQueue != queue)
            {
                queue->AddRef();
                ID3D12CommandQueue *previous = g_capturedCommandQueue;
                g_capturedCommandQueue = queue;
                g_capturedQueueFast.store(queue, std::memory_order_release);
                SafeRelease(previous);
                changed = true;
            }
        }

        if (changed)
        {
            GetOverlayLogger().Info(
                "Captured Direct3D 12 command queue %p",
                static_cast<void *>(queue));
        }
    }

    bool EnsureFactories()
    {
        Logger &logger = GetOverlayLogger();

        if (g_renderer.d2dFactory == nullptr)
        {
            D2D1_FACTORY_OPTIONS options{};
            const HRESULT hr = D2D1CreateFactory(
                D2D1_FACTORY_TYPE_SINGLE_THREADED,
                __uuidof(ID2D1Factory1),
                &options,
                reinterpret_cast<void **>(&g_renderer.d2dFactory));

            if (FAILED(hr) || g_renderer.d2dFactory == nullptr)
            {
                if (!g_renderer.factoryErrorLogged)
                {
                    logger.Error(
                        "Failed to create Direct2D factory (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.factoryErrorLogged = true;
                }
                return false;
            }
        }

        if (g_renderer.dwriteFactory == nullptr)
        {
            const HRESULT hr = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED,
                __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown **>(&g_renderer.dwriteFactory));

            if (FAILED(hr) || g_renderer.dwriteFactory == nullptr)
            {
                if (!g_renderer.factoryErrorLogged)
                {
                    logger.Error(
                        "Failed to create DirectWrite factory (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.factoryErrorLogged = true;
                }
                return false;
            }
        }

        return true;
    }

    void ReleaseDx12RenderTargets()
    {
        for (UINT i = 0; i < kMaxDx12Frames; ++i)
        {
            SafeRelease(g_renderer.dx12.frames[i].resource);
            g_renderer.dx12.frames[i].fenceValue = 0;
        }
    }

    void ReleaseDx12Frames()
    {
        ReleaseDx12RenderTargets();
        for (UINT i = 0; i < kMaxDx12Frames; ++i)
            SafeRelease(g_renderer.dx12.frames[i].commandAllocator);
    }

    bool WaitForDx12FenceValue(UINT64 value, DWORD timeoutMs = 1000)
    {
        Dx12Backend &backend = g_renderer.dx12;
        if (value == 0)
            return true;
        if (backend.fence == nullptr || backend.fenceEvent == nullptr)
            return false;
        if (backend.fence->GetCompletedValue() >= value)
            return true;
        if (FAILED(backend.fence->SetEventOnCompletion(value, backend.fenceEvent)))
            return false;
        return WaitForSingleObject(backend.fenceEvent, timeoutMs) == WAIT_OBJECT_0;
    }

    bool WaitForDx12Gpu(DWORD timeoutMs = 1000)
    {
        UINT64 highest = 0;
        for (UINT i = 0; i < kMaxDx12Frames; ++i)
        {
            if (g_renderer.dx12.frames[i].fenceValue > highest)
                highest = g_renderer.dx12.frames[i].fenceValue;
        }
        return WaitForDx12FenceValue(highest, timeoutMs);
    }

    void ReleaseDx12TextEntry(Dx12TextEntry &entry)
    {
        SafeRelease(entry.upload);
        SafeRelease(entry.texture);
        entry.width = 0;
        entry.height = 0;
        entry.uploadRowPitch = 0;
        entry.state = D3D12_RESOURCE_STATE_COMMON;
        entry.srvSlot = kInvalidSrvSlot;
        entry.cachedText.clear();
        entry.cachedFontSize = 0.0f;
        entry.dirty = true;
    }

    void ReleaseDx12TextEntries(Dx12Backend &backend)
    {
        for (auto &item : backend.textEntries)
            ReleaseDx12TextEntry(item.second);
        backend.textEntries.clear();
    }

    void ReleaseDx11TextEntry(Dx11TextEntry &entry)
    {
        SafeRelease(entry.srv);
        SafeRelease(entry.texture);
        entry.width = 0;
        entry.height = 0;
        entry.cachedText.clear();
        entry.cachedFontSize = 0.0f;
        entry.dirty = true;
    }

    void ReleaseDx11TextEntries(Dx11Backend &backend)
    {
        for (auto &item : backend.textEntries)
            ReleaseDx11TextEntry(item.second);
        backend.textEntries.clear();
    }

    void ReleaseDx12Backend()
    {
        // Make sure the GPU is done with overlay resources before releasing them.
        WaitForDx12Gpu(500);
        ReleaseDx12TextEntries(g_renderer.dx12);
        ReleaseDx12Frames();

        SafeRelease(g_renderer.dx12.commandList);
        SafeRelease(g_renderer.dx12.pipelineState);
        SafeRelease(g_renderer.dx12.rootSignature);
        SafeRelease(g_renderer.dx12.rtvHeap);
        SafeRelease(g_renderer.dx12.srvHeap);

        if (g_renderer.dx12.fenceEvent != nullptr)
        {
            CloseHandle(g_renderer.dx12.fenceEvent);
            g_renderer.dx12.fenceEvent = nullptr;
        }
        SafeRelease(g_renderer.dx12.fence);
        SafeRelease(g_renderer.dx12.queue);
        SafeRelease(g_renderer.dx12.device);
        g_renderer.dx12.ownsQueue = false;
        g_renderer.dx12.nextFenceValue = 0;
        g_renderer.dx12.rtvDescriptorSize = 0;
        g_renderer.dx12.srvDescriptorSize = 0;
        g_renderer.dx12.srvCpuHandle = {};
        g_renderer.dx12.srvGpuHandle = {};
        g_renderer.dx12.bufferWidth = 0;
        g_renderer.dx12.bufferHeight = 0;
        g_renderer.dx12.format = DXGI_FORMAT_UNKNOWN;
    }

    void ReleaseDx11Backend()
    {
        Dx11Backend &backend = g_renderer.dx11;
        SafeRelease(backend.rtv);
        ReleaseDx11TextEntries(backend);
        SafeRelease(backend.constantBuffer);
        SafeRelease(backend.samplerState);
        SafeRelease(backend.depthStencilState);
        SafeRelease(backend.rasterizerState);
        SafeRelease(backend.blendState);
        SafeRelease(backend.pixelShader);
        SafeRelease(backend.vertexShader);
        SafeRelease(backend.context);
        SafeRelease(backend.device);
        backend.bufferWidth = 0;
        backend.bufferHeight = 0;
        g_renderer.dx11PureActive = false;
    }

    void ReleaseRenderTargetResources()
    {
        WaitForDx12Gpu(500);
        SafeRelease(g_renderer.dx11Target);
        SafeRelease(g_renderer.dx11.rtv);
        g_renderer.dx11.bufferWidth = 0;
        g_renderer.dx11.bufferHeight = 0;
        g_renderer.dx11PureActive = false;
        ReleaseDx12RenderTargets();
        g_renderer.swapChain = nullptr;
        g_renderer.swapChainIsDx12 = false;
    }

    void ReleaseAllResources()
    {
        ReleaseRenderTargetResources();
        ReleaseDx11Backend();
        ReleaseDx12Backend();
        SafeRelease(g_renderer.textFormat);
        SafeRelease(g_renderer.dwriteFactory);
        SafeRelease(g_renderer.d2dFactory);
        g_renderer.textFormatSize = 0.0f;
        g_renderer.unsupportedSwapChainLogged = false;
        g_renderer.factoryErrorLogged = false;
        g_renderer.dx12BackendErrorLogged = false;
        g_renderer.dx11BackendErrorLogged = false;
        g_renderer.dx11TargetErrorLogged = false;
        g_renderer.backendLogged = false;
        g_renderer.frameInfoLogged = false;
        g_renderer.drawResultLogged = false;
        g_renderer.textFormatErrorLogged = false;
        g_renderer.drawErrorLogged = false;
        g_renderer.fontLogged = false;
        g_renderer.dx12TextLimitLogged = false;
        g_renderer.swapChainFormat = DXGI_FORMAT_UNKNOWN;
    }

    bool CreateDx11RenderTarget(IDXGISwapChain *swapChain)
    {
        Logger &logger = GetOverlayLogger();

        ID3D11Device *device = nullptr;
        const HRESULT deviceStatus = swapChain->GetDevice(
            __uuidof(ID3D11Device),
            reinterpret_cast<void **>(&device));

        if (FAILED(deviceStatus) || device == nullptr)
            return false;
        SafeRelease(device);

        IDXGISurface *surface = nullptr;
        const HRESULT surfaceStatus = swapChain->GetBuffer(
            0,
            __uuidof(IDXGISurface),
            reinterpret_cast<void **>(&surface));

        if (FAILED(surfaceStatus) || surface == nullptr)
        {
            logger.Warn(
                "Failed to get swap chain back buffer (HRESULT 0x%08lX)",
                static_cast<unsigned long>(surfaceStatus));
            return false;
        }

        DXGI_FORMAT targetFormat = g_renderer.swapChainFormat;
        if (targetFormat == DXGI_FORMAT_UNKNOWN)
            targetFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

        const D2D1_RENDER_TARGET_PROPERTIES properties =
            D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(
                    targetFormat,
                    D2D1_ALPHA_MODE_PREMULTIPLIED));

        const HRESULT targetStatus =
            g_renderer.d2dFactory->CreateDxgiSurfaceRenderTarget(
                surface,
                &properties,
                &g_renderer.dx11Target);
        surface->Release();

        if (FAILED(targetStatus) || g_renderer.dx11Target == nullptr)
        {
            if (!g_renderer.dx11TargetErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct2D render target (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(targetStatus));
                g_renderer.dx11TargetErrorLogged = true;
            }
            return false;
        }

        g_renderer.dx11Target->SetTextAntialiasMode(
            D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }

    bool CreateDx12QueueAndFence(Dx12Backend &backend)
    {
        D3D12_COMMAND_QUEUE_DESC queueDescription{};
        queueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        queueDescription.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

        HRESULT hr = backend.device->CreateCommandQueue(
            &queueDescription,
            __uuidof(ID3D12CommandQueue),
            reinterpret_cast<void **>(&backend.queue));
        if (FAILED(hr) || backend.queue == nullptr)
            return false;

        backend.ownsQueue = true;
        return true;
    }

    bool EnsureDx12FenceAndEvent(Dx12Backend &backend)
    {
        if (backend.fence != nullptr && backend.fenceEvent != nullptr)
            return true;

        const HRESULT hr = backend.device->CreateFence(
            0,
            D3D12_FENCE_FLAG_NONE,
            __uuidof(ID3D12Fence),
            reinterpret_cast<void **>(&backend.fence));
        if (FAILED(hr) || backend.fence == nullptr)
            return false;

        backend.fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        return backend.fenceEvent != nullptr;
    }

    const char *GetOverlayShaderSource()
    {
        return
            "cbuffer Params : register(b0)\n"
            "{\n"
            "    float4 rect;\n"
            "    float4 color;\n"
            "    float4 viewport;\n"
            "};\n"
            "Texture2D overlayTexture : register(t0);\n"
            "SamplerState overlaySampler : register(s0);\n"
            "struct VSOut\n"
            "{\n"
            "    float4 position : SV_POSITION;\n"
            "    float2 uv : TEXCOORD0;\n"
            "};\n"
            "VSOut VSMain(uint vertexId : SV_VertexID)\n"
            "{\n"
            "    float2 corner = float2(\n"
            "        (vertexId == 1 || vertexId == 3 || vertexId == 4) ? 1.0 : 0.0,\n"
            "        (vertexId == 2 || vertexId == 4 || vertexId == 5) ? 1.0 : 0.0);\n"
            "    float2 pixel = rect.xy + corner * rect.zw;\n"
            "    float2 ndc = float2(\n"
            "        pixel.x / viewport.x * 2.0 - 1.0,\n"
            "        1.0 - pixel.y / viewport.y * 2.0);\n"
            "    VSOut output;\n"
            "    output.position = float4(ndc, 0.0, 1.0);\n"
            "    output.uv = corner;\n"
            "    return output;\n"
            "}\n"
            "float4 PSMain(VSOut input) : SV_TARGET\n"
            "{\n"
            "    float mask = overlayTexture.Sample(overlaySampler, input.uv).r;\n"
            "    return float4(color.rgb, color.a * mask);\n"
            "}\n";
    }

    typedef HRESULT(WINAPI *D3DCompileProc)(
        LPCVOID,
        SIZE_T,
        LPCSTR,
        const D3D_SHADER_MACRO *,
        ID3DInclude *,
        LPCSTR,
        LPCSTR,
        UINT,
        UINT,
        ID3DBlob **,
        ID3DBlob **);

    bool CreateDx12Pipeline(Dx12Backend &backend)
    {
        Logger &logger = GetOverlayLogger();

        D3D12_ROOT_PARAMETER parameters[2]{};
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[0].Constants.ShaderRegister = 0;
        parameters[0].Constants.RegisterSpace = 0;
        parameters[0].Constants.Num32BitValues = 12;
        parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

        D3D12_DESCRIPTOR_RANGE descriptorRange{};
        descriptorRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        descriptorRange.NumDescriptors = 1;
        descriptorRange.BaseShaderRegister = 0;
        descriptorRange.RegisterSpace = 0;
        descriptorRange.OffsetInDescriptorsFromTableStart = 0;

        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[1].DescriptorTable.NumDescriptorRanges = 1;
        parameters[1].DescriptorTable.pDescriptorRanges = &descriptorRange;
        parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
        sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.MipLODBias = 0.0f;
        sampler.MaxAnisotropy = 1;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        sampler.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
        sampler.MinLOD = 0.0f;
        sampler.MaxLOD = D3D12_FLOAT32_MAX;
        sampler.ShaderRegister = 0;
        sampler.RegisterSpace = 0;
        sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC rootDescription{};
        rootDescription.NumParameters = 2;
        rootDescription.pParameters = parameters;
        rootDescription.NumStaticSamplers = 1;
        rootDescription.pStaticSamplers = &sampler;
        rootDescription.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        ID3DBlob *signatureBlob = nullptr;
        ID3DBlob *errorBlob = nullptr;
        HRESULT hr = D3D12SerializeRootSignature(
            &rootDescription,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &signatureBlob,
            &errorBlob);
        if (FAILED(hr) || signatureBlob == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "D3D12SerializeRootSignature failed (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx12BackendErrorLogged = true;
            }
            SafeRelease(errorBlob);
            SafeRelease(signatureBlob);
            return false;
        }
        SafeRelease(errorBlob);

        hr = backend.device->CreateRootSignature(
            0,
            signatureBlob->GetBufferPointer(),
            signatureBlob->GetBufferSize(),
            __uuidof(ID3D12RootSignature),
            reinterpret_cast<void **>(&backend.rootSignature));
        signatureBlob->Release();
        if (FAILED(hr) || backend.rootSignature == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "CreateRootSignature failed (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx12BackendErrorLogged = true;
            }
            return false;
        }

        HMODULE compilerModule = LoadLibraryW(L"d3dcompiler_47.dll");
        if (compilerModule == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn("d3dcompiler_47.dll could not be loaded");
                g_renderer.dx12BackendErrorLogged = true;
            }
            return false;
        }

        D3DCompileProc compile = nullptr;
        FARPROC compileAddress = GetProcAddress(compilerModule, "D3DCompile");
        static_assert(sizeof(compile) == sizeof(compileAddress), "function pointer size");
        std::memcpy(&compile, &compileAddress, sizeof(compile));
        if (compile == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn("D3DCompile could not be resolved");
                g_renderer.dx12BackendErrorLogged = true;
            }
            FreeLibrary(compilerModule);
            return false;
        }

        const char *shaderSource = GetOverlayShaderSource();
        const SIZE_T shaderLength = std::strlen(shaderSource);

        ID3DBlob *vertexShader = nullptr;
        ID3DBlob *pixelShader = nullptr;
        hr = compile(
            shaderSource,
            shaderLength,
            "ControlOverlayShader",
            nullptr,
            nullptr,
            "VSMain",
            "vs_5_0",
            D3DCOMPILE_OPTIMIZATION_LEVEL3,
            0,
            &vertexShader,
            &errorBlob);
        if (FAILED(hr) || vertexShader == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to compile overlay vertex shader (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx12BackendErrorLogged = true;
            }
            SafeRelease(errorBlob);
            SafeRelease(vertexShader);
            FreeLibrary(compilerModule);
            return false;
        }
        SafeRelease(errorBlob);

        hr = compile(
            shaderSource,
            shaderLength,
            "ControlOverlayShader",
            nullptr,
            nullptr,
            "PSMain",
            "ps_5_0",
            D3DCOMPILE_OPTIMIZATION_LEVEL3,
            0,
            &pixelShader,
            &errorBlob);
        if (FAILED(hr) || pixelShader == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to compile overlay pixel shader (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx12BackendErrorLogged = true;
            }
            SafeRelease(errorBlob);
            SafeRelease(pixelShader);
            SafeRelease(vertexShader);
            FreeLibrary(compilerModule);
            return false;
        }
        SafeRelease(errorBlob);
        FreeLibrary(compilerModule);

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDescription{};
        pipelineDescription.pRootSignature = backend.rootSignature;
        pipelineDescription.VS.pShaderBytecode = vertexShader->GetBufferPointer();
        pipelineDescription.VS.BytecodeLength = vertexShader->GetBufferSize();
        pipelineDescription.PS.pShaderBytecode = pixelShader->GetBufferPointer();
        pipelineDescription.PS.BytecodeLength = pixelShader->GetBufferSize();
        pipelineDescription.BlendState.AlphaToCoverageEnable = FALSE;
        pipelineDescription.BlendState.IndependentBlendEnable = FALSE;
        D3D12_RENDER_TARGET_BLEND_DESC &renderTargetBlend =
            pipelineDescription.BlendState.RenderTarget[0];
        renderTargetBlend.BlendEnable = TRUE;
        renderTargetBlend.LogicOpEnable = FALSE;
        renderTargetBlend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
        renderTargetBlend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        renderTargetBlend.BlendOp = D3D12_BLEND_OP_ADD;
        renderTargetBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
        renderTargetBlend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        renderTargetBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        renderTargetBlend.LogicOp = D3D12_LOGIC_OP_NOOP;
        renderTargetBlend.RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_ALL;
        pipelineDescription.SampleMask = UINT_MAX;
        pipelineDescription.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pipelineDescription.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pipelineDescription.RasterizerState.FrontCounterClockwise = FALSE;
        pipelineDescription.RasterizerState.DepthClipEnable = TRUE;
        pipelineDescription.DepthStencilState.DepthEnable = FALSE;
        pipelineDescription.DepthStencilState.DepthWriteMask =
            D3D12_DEPTH_WRITE_MASK_ZERO;
        pipelineDescription.DepthStencilState.DepthFunc =
            D3D12_COMPARISON_FUNC_ALWAYS;
        pipelineDescription.DepthStencilState.StencilEnable = FALSE;
        pipelineDescription.PrimitiveTopologyType =
            D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pipelineDescription.NumRenderTargets = 1;
        pipelineDescription.RTVFormats[0] = backend.format;
        pipelineDescription.SampleDesc.Count = 1;

        hr = backend.device->CreateGraphicsPipelineState(
            &pipelineDescription,
            __uuidof(ID3D12PipelineState),
            reinterpret_cast<void **>(&backend.pipelineState));
        vertexShader->Release();
        pixelShader->Release();

        if (FAILED(hr) || backend.pipelineState == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "CreateGraphicsPipelineState failed (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx12BackendErrorLogged = true;
            }
            return false;
        }

        return true;
    }

    bool EnsureDx12Backend(ID3D12Device *device)
    {
        Logger &logger = GetOverlayLogger();
        Dx12Backend &backend = g_renderer.dx12;

        if (backend.device != nullptr && backend.device == device &&
            backend.commandList != nullptr && backend.pipelineState != nullptr &&
            backend.format == g_renderer.swapChainFormat)
        {
            return true;
        }

        ReleaseDx12Backend();

        device->AddRef();
        backend.device = device;
        backend.format = g_renderer.swapChainFormat;
        if (backend.format == DXGI_FORMAT_UNKNOWN)
        {
            logger.Warn("Direct3D 12 swap chain format is unknown; overlay skipped");
            ReleaseDx12Backend();
            return false;
        }

        // Prefer the game's own direct queue so overlay rendering is ordered after
        // the game's frame and before the swap chain Present call.
        ID3D12CommandQueue *captured = AcquireCapturedQueue();
        if (captured != nullptr)
        {
            ID3D12Device *queueDevice = nullptr;
            const HRESULT deviceStatus = captured->GetDevice(
                __uuidof(ID3D12Device),
                reinterpret_cast<void **>(&queueDevice));
            if (SUCCEEDED(deviceStatus) && queueDevice == device)
            {
                backend.queue = captured;
                backend.ownsQueue = false;
                captured = nullptr; // Ownership transferred to backend.
                logger.Info(
                    "Text overlay will submit work on the game's Direct3D 12 command queue");
            }
            SafeRelease(queueDevice);
            SafeRelease(captured);
        }

        if (backend.queue == nullptr)
        {
            logger.Warn(
                "No game Direct3D 12 command queue captured; using a dedicated overlay queue");
            if (!CreateDx12QueueAndFence(backend))
            {
                if (!g_renderer.dx12BackendErrorLogged)
                {
                    logger.Warn(
                        "Failed to create Direct3D 12 command queue for overlay");
                    g_renderer.dx12BackendErrorLogged = true;
                }
                ReleaseDx12Backend();
                return false;
            }
        }

        if (!EnsureDx12FenceAndEvent(backend))
        {
            logger.Warn("Failed to create Direct3D 12 fence for overlay");
            ReleaseDx12Backend();
            return false;
        }

        D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDescription{};
        rtvHeapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvHeapDescription.NumDescriptors = kMaxDx12Frames;
        rtvHeapDescription.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        HRESULT hr = backend.device->CreateDescriptorHeap(
            &rtvHeapDescription,
            __uuidof(ID3D12DescriptorHeap),
            reinterpret_cast<void **>(&backend.rtvHeap));
        if (FAILED(hr) || backend.rtvHeap == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }
        backend.rtvDescriptorSize = backend.device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_DESCRIPTOR_HEAP_DESC srvHeapDescription{};
        srvHeapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvHeapDescription.NumDescriptors = kMaxDx12TextItems;
        srvHeapDescription.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        hr = backend.device->CreateDescriptorHeap(
            &srvHeapDescription,
            __uuidof(ID3D12DescriptorHeap),
            reinterpret_cast<void **>(&backend.srvHeap));
        if (FAILED(hr) || backend.srvHeap == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }
        backend.srvDescriptorSize = backend.device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        backend.srvCpuHandle = backend.srvHeap->GetCPUDescriptorHandleForHeapStart();
        backend.srvGpuHandle = backend.srvHeap->GetGPUDescriptorHandleForHeapStart();

        for (UINT i = 0; i < kMaxDx12Frames; ++i)
        {
            hr = backend.device->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT,
                __uuidof(ID3D12CommandAllocator),
                reinterpret_cast<void **>(&backend.frames[i].commandAllocator));
            if (FAILED(hr) || backend.frames[i].commandAllocator == nullptr)
            {
                ReleaseDx12Backend();
                return false;
            }
        }

        hr = backend.device->CreateCommandList(
            0,
            D3D12_COMMAND_LIST_TYPE_DIRECT,
            backend.frames[0].commandAllocator,
            nullptr,
            __uuidof(ID3D12GraphicsCommandList),
            reinterpret_cast<void **>(&backend.commandList));
        if (FAILED(hr) || backend.commandList == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }
        backend.commandList->Close();

        if (!CreateDx12Pipeline(backend))
        {
            ReleaseDx12Backend();
            return false;
        }

        return true;
    }

    bool CreateDx12RenderTarget(ID3D12Device *device)
    {
        if (!EnsureDx12Backend(device))
            return false;

        g_renderer.swapChainIsDx12 = true;
        return true;
    }

    bool CreateDx11PurePipeline(Dx11Backend &backend)
    {
        Logger &logger = GetOverlayLogger();

        HMODULE compilerModule = LoadLibraryW(L"d3dcompiler_47.dll");
        if (compilerModule == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "d3dcompiler_47.dll could not be loaded for Direct3D 11 overlay");
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3DCompileProc compile = nullptr;
        FARPROC compileAddress = GetProcAddress(compilerModule, "D3DCompile");
        static_assert(
            sizeof(compile) == sizeof(compileAddress),
            "function pointer size");
        std::memcpy(&compile, &compileAddress, sizeof(compile));
        if (compile == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn("D3DCompile could not be resolved for Direct3D 11 overlay");
                g_renderer.dx11BackendErrorLogged = true;
            }
            FreeLibrary(compilerModule);
            return false;
        }

        const char *shaderSource = GetOverlayShaderSource();
        const SIZE_T shaderLength = std::strlen(shaderSource);

        ID3DBlob *vertexBlob = nullptr;
        ID3DBlob *pixelBlob = nullptr;
        ID3DBlob *errorBlob = nullptr;
        HRESULT hr = compile(
            shaderSource,
            shaderLength,
            "ControlOverlayShader",
            nullptr,
            nullptr,
            "VSMain",
            "vs_4_0",
            D3DCOMPILE_OPTIMIZATION_LEVEL3,
            0,
            &vertexBlob,
            &errorBlob);
        if (FAILED(hr) || vertexBlob == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to compile Direct3D 11 overlay vertex shader (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            SafeRelease(errorBlob);
            SafeRelease(vertexBlob);
            FreeLibrary(compilerModule);
            return false;
        }
        SafeRelease(errorBlob);

        hr = compile(
            shaderSource,
            shaderLength,
            "ControlOverlayShader",
            nullptr,
            nullptr,
            "PSMain",
            "ps_4_0",
            D3DCOMPILE_OPTIMIZATION_LEVEL3,
            0,
            &pixelBlob,
            &errorBlob);
        if (FAILED(hr) || pixelBlob == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to compile Direct3D 11 overlay pixel shader (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            SafeRelease(errorBlob);
            SafeRelease(pixelBlob);
            SafeRelease(vertexBlob);
            FreeLibrary(compilerModule);
            return false;
        }
        SafeRelease(errorBlob);
        FreeLibrary(compilerModule);

        hr = backend.device->CreateVertexShader(
            vertexBlob->GetBufferPointer(),
            vertexBlob->GetBufferSize(),
            nullptr,
            &backend.vertexShader);
        if (SUCCEEDED(hr))
        {
            hr = backend.device->CreatePixelShader(
                pixelBlob->GetBufferPointer(),
                pixelBlob->GetBufferSize(),
                nullptr,
                &backend.pixelShader);
        }
        SafeRelease(vertexBlob);
        SafeRelease(pixelBlob);

        if (FAILED(hr) ||
            backend.vertexShader == nullptr ||
            backend.pixelShader == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay shaders (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_BLEND_DESC blendDescription{};
        blendDescription.AlphaToCoverageEnable = FALSE;
        blendDescription.IndependentBlendEnable = FALSE;
        D3D11_RENDER_TARGET_BLEND_DESC &targetBlend =
            blendDescription.RenderTarget[0];
        targetBlend.BlendEnable = TRUE;
        targetBlend.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        targetBlend.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        targetBlend.BlendOp = D3D11_BLEND_OP_ADD;
        targetBlend.SrcBlendAlpha = D3D11_BLEND_ONE;
        targetBlend.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        targetBlend.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        targetBlend.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        hr = backend.device->CreateBlendState(
            &blendDescription,
            &backend.blendState);
        if (FAILED(hr) || backend.blendState == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay blend state (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_RASTERIZER_DESC rasterizerDescription{};
        rasterizerDescription.FillMode = D3D11_FILL_SOLID;
        rasterizerDescription.CullMode = D3D11_CULL_NONE;
        rasterizerDescription.FrontCounterClockwise = FALSE;
        rasterizerDescription.DepthClipEnable = TRUE;
        rasterizerDescription.ScissorEnable = FALSE;
        rasterizerDescription.MultisampleEnable = FALSE;
        rasterizerDescription.AntialiasedLineEnable = FALSE;
        hr = backend.device->CreateRasterizerState(
            &rasterizerDescription,
            &backend.rasterizerState);
        if (FAILED(hr) || backend.rasterizerState == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay rasterizer state (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_DEPTH_STENCIL_DESC depthDescription{};
        depthDescription.DepthEnable = FALSE;
        depthDescription.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depthDescription.DepthFunc = D3D11_COMPARISON_ALWAYS;
        depthDescription.StencilEnable = FALSE;
        hr = backend.device->CreateDepthStencilState(
            &depthDescription,
            &backend.depthStencilState);
        if (FAILED(hr) || backend.depthStencilState == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay depth-stencil state (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_SAMPLER_DESC samplerDescription{};
        samplerDescription.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        samplerDescription.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDescription.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDescription.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDescription.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samplerDescription.MinLOD = 0.0f;
        samplerDescription.MaxLOD = D3D11_FLOAT32_MAX;
        hr = backend.device->CreateSamplerState(
            &samplerDescription,
            &backend.samplerState);
        if (FAILED(hr) || backend.samplerState == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay sampler state (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_BUFFER_DESC bufferDescription{};
        bufferDescription.ByteWidth = sizeof(OverlayConstants);
        bufferDescription.Usage = D3D11_USAGE_DYNAMIC;
        bufferDescription.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bufferDescription.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        bufferDescription.MiscFlags = 0;
        bufferDescription.StructureByteStride = 0;
        hr = backend.device->CreateBuffer(
            &bufferDescription,
            nullptr,
            &backend.constantBuffer);
        if (FAILED(hr) || backend.constantBuffer == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay constant buffer (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(hr));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        return true;
    }

    bool EnsureDx11Backend(
        ID3D11Device *device,
        ID3D11DeviceContext *context)
    {
        Dx11Backend &backend = g_renderer.dx11;
        if (backend.device == device &&
            backend.context == context &&
            backend.vertexShader != nullptr &&
            backend.pixelShader != nullptr &&
            backend.constantBuffer != nullptr)
        {
            return true;
        }

        ReleaseDx11Backend();

        device->AddRef();
        context->AddRef();
        backend.device = device;
        backend.context = context;

        if (!CreateDx11PurePipeline(backend))
        {
            ReleaseDx11Backend();
            return false;
        }

        return true;
    }

    bool CreateDx11PureRenderTarget(IDXGISwapChain *swapChain)
    {
        Logger &logger = GetOverlayLogger();

        ID3D11Device *device = nullptr;
        const HRESULT deviceStatus = swapChain->GetDevice(
            __uuidof(ID3D11Device),
            reinterpret_cast<void **>(&device));
        if (FAILED(deviceStatus) || device == nullptr)
            return false;

        ID3D11DeviceContext *context = nullptr;
        device->GetImmediateContext(&context);
        if (context == nullptr)
        {
            device->Release();
            return false;
        }

        const bool backendReady = EnsureDx11Backend(device, context);
        context->Release();
        device->Release();
        if (!backendReady)
            return false;

        Dx11Backend &backend = g_renderer.dx11;
        ID3D11Texture2D *backBuffer = nullptr;
        const HRESULT bufferStatus = swapChain->GetBuffer(
            0,
            __uuidof(ID3D11Texture2D),
            reinterpret_cast<void **>(&backBuffer));
        if (FAILED(bufferStatus) || backBuffer == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to get Direct3D 11 back buffer (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(bufferStatus));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        D3D11_TEXTURE2D_DESC bufferDescription{};
        backBuffer->GetDesc(&bufferDescription);
        backend.bufferWidth = bufferDescription.Width;
        backend.bufferHeight = bufferDescription.Height;

        const HRESULT rtvStatus = backend.device->CreateRenderTargetView(
            backBuffer,
            nullptr,
            &backend.rtv);
        backBuffer->Release();
        if (FAILED(rtvStatus) || backend.rtv == nullptr)
        {
            if (!g_renderer.dx11BackendErrorLogged)
            {
                logger.Warn(
                    "Failed to create Direct3D 11 overlay render target view (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(rtvStatus));
                g_renderer.dx11BackendErrorLogged = true;
            }
            return false;
        }

        g_renderer.dx11PureActive = true;
        return true;
    }

    bool CreateRenderTarget(IDXGISwapChain *swapChain)
    {
        if (swapChain == nullptr)
            return false;

        Logger &logger = GetOverlayLogger();

        DXGI_SWAP_CHAIN_DESC swapChainDescription{};
        if (SUCCEEDED(swapChain->GetDesc(&swapChainDescription)))
        {
            g_renderer.swapChainFormat =
                swapChainDescription.BufferDesc.Format;
        }
        else
        {
            g_renderer.swapChainFormat = DXGI_FORMAT_UNKNOWN;
        }

        ID3D12Device *d3d12Device = nullptr;
        const HRESULT d3d12Status = swapChain->GetDevice(
            __uuidof(ID3D12Device),
            reinterpret_cast<void **>(&d3d12Device));

        if (SUCCEEDED(d3d12Status) && d3d12Device != nullptr)
        {
            const bool ok = CreateDx12RenderTarget(d3d12Device);
            d3d12Device->Release();

            if (ok)
            {
                g_renderer.swapChain = swapChain;
                g_renderer.swapChainIsDx12 = true;
                if (!g_renderer.backendLogged)
                {
                    logger.Info(
                        "Text overlay using Direct3D 12 backend (swap chain format %d)",
                        static_cast<int>(g_renderer.swapChainFormat));
                    g_renderer.backendLogged = true;
                }
                return true;
            }
        }

        if (CreateDx11PureRenderTarget(swapChain))
        {
            g_renderer.swapChain = swapChain;
            g_renderer.swapChainIsDx12 = false;
            if (!g_renderer.backendLogged)
            {
                logger.Info(
                    "Text overlay using Direct3D 11 backend (swap chain format %d)",
                    static_cast<int>(g_renderer.swapChainFormat));
                g_renderer.backendLogged = true;
            }
            return true;
        }

        // Fallback for devices where the pure D3D11 path is unavailable.
        if (!EnsureFactories())
            return false;

        if (CreateDx11RenderTarget(swapChain))
        {
            g_renderer.swapChain = swapChain;
            g_renderer.swapChainIsDx12 = false;
            g_renderer.dx11PureActive = false;
            if (!g_renderer.backendLogged)
            {
                logger.Info(
                    "Text overlay using Direct2D fallback (swap chain format %d)",
                    static_cast<int>(g_renderer.swapChainFormat));
                g_renderer.backendLogged = true;
            }
            return true;
        }

        if (!g_renderer.unsupportedSwapChainLogged)
        {
            logger.Warn(
                "Swap chain is backed by neither direct Direct3D 11 nor Direct2D; overlay skipped");
            g_renderer.unsupportedSwapChainLogged = true;
        }
        return false;
    }

    void EnsureTextFormat(float fontSize)
    {
        if (g_renderer.dwriteFactory == nullptr)
            return;

        if (g_renderer.textFormat != nullptr &&
            g_renderer.textFormatSize == fontSize)
        {
            return;
        }

        SafeRelease(g_renderer.textFormat);
        g_renderer.textFormatSize = 0.0f;

        std::wstring chosenFamily;
        IDWriteFontCollection *collection = nullptr;
        if (SUCCEEDED(g_renderer.dwriteFactory->GetSystemFontCollection(
                &collection,
                FALSE)) &&
            collection != nullptr)
        {
            const wchar_t *preferred[] = {
                L"Consolas",
                L"Segoe UI",
                L"Arial",
                L"Tahoma",
            };
            for (const wchar_t *family : preferred)
            {
                BOOL exists = FALSE;
                UINT32 familyIndex = 0;
                if (SUCCEEDED(collection->FindFamilyName(
                        family,
                        &familyIndex,
                        &exists)) &&
                    exists)
                {
                    chosenFamily = family;
                    break;
                }
            }

            if (chosenFamily.empty() &&
                collection->GetFontFamilyCount() > 0)
            {
                IDWriteFontFamily *family = nullptr;
                if (SUCCEEDED(collection->GetFontFamily(0, &family)) &&
                    family != nullptr)
                {
                    IDWriteLocalizedStrings *names = nullptr;
                    if (SUCCEEDED(family->GetFamilyNames(&names)) &&
                        names != nullptr)
                    {
                        UINT32 nameIndex = 0;
                        BOOL nameExists = FALSE;
                        if (FAILED(names->FindLocaleName(
                                L"en-us",
                                &nameIndex,
                                &nameExists)) ||
                            !nameExists)
                        {
                            nameIndex = 0;
                        }

                        UINT32 nameLength = 0;
                        if (SUCCEEDED(names->GetStringLength(
                                nameIndex,
                                &nameLength)) &&
                            nameLength > 0)
                        {
                            std::wstring familyName(
                                static_cast<std::size_t>(nameLength) + 1,
                                L'\0');
                            if (SUCCEEDED(names->GetString(
                                    nameIndex,
                                    familyName.data(),
                                    nameLength + 1)))
                            {
                                familyName.resize(nameLength);
                                chosenFamily = familyName;
                            }
                        }
                        names->Release();
                    }
                    family->Release();
                }
            }
            collection->Release();
        }

        if (chosenFamily.empty())
            chosenFamily = L"Arial";

        const HRESULT hr = g_renderer.dwriteFactory->CreateTextFormat(
            chosenFamily.c_str(),
            nullptr,
            DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            fontSize,
            L"en-us",
            &g_renderer.textFormat);

        if (FAILED(hr) || g_renderer.textFormat == nullptr)
        {
            if (!g_renderer.textFormatErrorLogged)
            {
                Logger &logger = GetOverlayLogger();
                logger.Warn(
                    "Failed to create DirectWrite text format at %.1fpx (HRESULT 0x%08lX)",
                    fontSize,
                    static_cast<unsigned long>(hr));
                g_renderer.textFormatErrorLogged = true;
            }
            return;
        }

        g_renderer.textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        g_renderer.textFormat->SetParagraphAlignment(
            DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        g_renderer.textFormatSize = fontSize;

        if (!g_renderer.fontLogged)
        {
            const std::string familyUtf8 = WideToUtf8(chosenFamily.c_str());
            GetOverlayLogger().Info(
                "DirectWrite text format uses font '%s' at %.1fpx",
                familyUtf8.c_str(),
                fontSize);
            g_renderer.fontLogged = true;
        }
    }

    HRESULT DrawOverlayText(
        ID2D1RenderTarget *target,
        const OverlayConfig &config,
        const D2D1_RECT_F &layoutRect)
    {
        const D2D1_COLOR_F color = D2D1::ColorF(
            config.red,
            config.green,
            config.blue,
            config.alpha);

        ID2D1SolidColorBrush *brush = nullptr;
        const HRESULT brushStatus = target->CreateSolidColorBrush(color, &brush);
        if (FAILED(brushStatus) || brush == nullptr)
        {
            if (!g_renderer.drawErrorLogged)
            {
                GetOverlayLogger().Warn(
                    "CreateSolidColorBrush failed (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(brushStatus));
                g_renderer.drawErrorLogged = true;
            }
            return E_FAIL;
        }

        target->BeginDraw();
        target->DrawText(
            config.text.c_str(),
            static_cast<UINT32>(config.text.size()),
            g_renderer.textFormat,
            layoutRect,
            brush,
            D2D1_DRAW_TEXT_OPTIONS_NONE,
            DWRITE_MEASURING_MODE_NATURAL);
        const HRESULT drawStatus = target->EndDraw();
        brush->Release();

        if (FAILED(drawStatus) && !g_renderer.drawErrorLogged)
        {
            GetOverlayLogger().Warn(
                "Direct2D draw failed (HRESULT 0x%08lX)",
                static_cast<unsigned long>(drawStatus));
            g_renderer.drawErrorLogged = true;
        }
        return drawStatus;
    }

    bool RenderOverlayTextBitmap(
        const std::wstring &text,
        float fontSize,
        std::vector<unsigned char> &outPixels,
        UINT &outWidth,
        UINT &outHeight,
        std::wstring &outFace)
    {
        HDC deviceContext = CreateCompatibleDC(nullptr);
        if (deviceContext == nullptr)
            return false;

        const int pixelHeight =
            fontSize < 1.0f ? 1 : static_cast<int>(std::lround(fontSize));
        const wchar_t *candidates[] = {
            L"Consolas",
            L"Segoe UI",
            L"Arial",
            L"Tahoma",
        };

        HFONT font = nullptr;
        HGDIOBJ previousFont = nullptr;
        outFace.clear();
        for (const wchar_t *candidate : candidates)
        {
            HFONT candidateFont = CreateFontW(
                -pixelHeight,
                0,
                0,
                0,
                FW_NORMAL,
                FALSE,
                FALSE,
                FALSE,
                DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE,
                candidate);
            if (candidateFont == nullptr)
                continue;
            HGDIOBJ oldFont = SelectObject(deviceContext, candidateFont);
            wchar_t faceName[LF_FACESIZE]{};
            GetTextFaceW(deviceContext, LF_FACESIZE, faceName);
            if (_wcsicmp(faceName, candidate) == 0)
            {
                font = candidateFont;
                previousFont = oldFont;
                outFace = faceName;
                break;
            }
            SelectObject(deviceContext, oldFont);
            DeleteObject(candidateFont);
        }

        if (font == nullptr)
        {
            font = CreateFontW(
                -pixelHeight,
                0,
                0,
                0,
                FW_NORMAL,
                FALSE,
                FALSE,
                FALSE,
                DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE,
                L"Arial");
            if (font == nullptr)
            {
                DeleteDC(deviceContext);
                return false;
            }
            previousFont = SelectObject(deviceContext, font);
            wchar_t faceName[LF_FACESIZE]{};
            GetTextFaceW(deviceContext, LF_FACESIZE, faceName);
            outFace = faceName;
        }

        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, RGB(255, 255, 255));

        RECT measureRect{};
        DrawTextW(
            deviceContext,
            text.c_str(),
            static_cast<int>(text.size()),
            &measureRect,
            DT_CALCRECT | DT_NOPREFIX | DT_LEFT);
        const UINT width = static_cast<UINT>(measureRect.right) + 2;
        const UINT height = static_cast<UINT>(measureRect.bottom) + 2;
        if (width == 0 || height == 0)
        {
            SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return false;
        }

        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = static_cast<LONG>(width);
        bitmapInfo.bmiHeader.biHeight = -static_cast<LONG>(height);
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;

        void *bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(
            deviceContext,
            &bitmapInfo,
            DIB_RGB_COLORS,
            &bits,
            nullptr,
            0);
        if (bitmap == nullptr || bits == nullptr)
        {
            if (bitmap != nullptr)
                DeleteObject(bitmap);
            SelectObject(deviceContext, previousFont);
            DeleteObject(font);
            DeleteDC(deviceContext);
            return false;
        }

        HGDIOBJ previousBitmap = SelectObject(deviceContext, bitmap);
        std::memset(bits, 0, static_cast<std::size_t>(width) * height * 4);

        RECT textRect{};
        textRect.right = static_cast<LONG>(width);
        textRect.bottom = static_cast<LONG>(height);
        DrawTextW(
            deviceContext,
            text.c_str(),
            static_cast<int>(text.size()),
            &textRect,
            DT_NOPREFIX | DT_LEFT | DT_TOP);

        outPixels.resize(static_cast<std::size_t>(width) * height * 4);
        std::memcpy(outPixels.data(), bits, outPixels.size());
        outWidth = width;
        outHeight = height;

        SelectObject(deviceContext, previousBitmap);
        DeleteObject(bitmap);
        SelectObject(deviceContext, previousFont);
        DeleteObject(font);
        DeleteDC(deviceContext);
        return true;
    }

    bool EnsureDx11TextResources(
        Dx11Backend &backend,
        Dx11TextEntry &entry,
        const std::vector<unsigned char> &pixels,
        UINT width,
        UINT height)
    {
        Logger &logger = GetOverlayLogger();

        if (entry.texture == nullptr ||
            entry.srv == nullptr ||
            entry.width != width ||
            entry.height != height)
        {
            SafeRelease(entry.srv);
            SafeRelease(entry.texture);
            entry.width = 0;
            entry.height = 0;

            D3D11_TEXTURE2D_DESC textureDescription{};
            textureDescription.Width = width;
            textureDescription.Height = height;
            textureDescription.MipLevels = 1;
            textureDescription.ArraySize = 1;
            textureDescription.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            textureDescription.SampleDesc.Count = 1;
            textureDescription.Usage = D3D11_USAGE_DEFAULT;
            textureDescription.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            HRESULT hr = backend.device->CreateTexture2D(
                &textureDescription,
                nullptr,
                &entry.texture);
            if (FAILED(hr) || entry.texture == nullptr)
            {
                if (!g_renderer.dx11BackendErrorLogged)
                {
                    logger.Warn(
                        "Failed to create Direct3D 11 overlay text texture (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.dx11BackendErrorLogged = true;
                }
                return false;
            }

            D3D11_SHADER_RESOURCE_VIEW_DESC viewDescription{};
            viewDescription.Format = textureDescription.Format;
            viewDescription.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            viewDescription.Texture2D.MostDetailedMip = 0;
            viewDescription.Texture2D.MipLevels = 1;
            hr = backend.device->CreateShaderResourceView(
                entry.texture,
                &viewDescription,
                &entry.srv);
            if (FAILED(hr) || entry.srv == nullptr)
            {
                if (!g_renderer.dx11BackendErrorLogged)
                {
                    logger.Warn(
                        "Failed to create Direct3D 11 overlay text view (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.dx11BackendErrorLogged = true;
                }
                SafeRelease(entry.texture);
                return false;
            }

            entry.width = width;
            entry.height = height;
        }

        backend.context->UpdateSubresource(
            entry.texture,
            0,
            nullptr,
            pixels.data(),
            width * 4,
            0);
        return true;
    }

    HRESULT RenderDx11PureOverlay(const std::vector<OverlayItem> &items)
    {
        Dx11Backend &backend = g_renderer.dx11;
        Logger &logger = GetOverlayLogger();

        if (backend.device == nullptr ||
            backend.context == nullptr ||
            backend.rtv == nullptr ||
            backend.vertexShader == nullptr ||
            backend.pixelShader == nullptr ||
            backend.blendState == nullptr ||
            backend.rasterizerState == nullptr ||
            backend.depthStencilState == nullptr ||
            backend.samplerState == nullptr ||
            backend.constantBuffer == nullptr)
        {
            return E_FAIL;
        }

        // Release cached textures for text instances that no longer exist.
        for (auto it = backend.textEntries.begin();
             it != backend.textEntries.end();)
        {
            bool stillUsed = false;
            for (const OverlayItem &item : items)
            {
                if (item.id == it->first)
                {
                    stillUsed = true;
                    break;
                }
            }

            if (!stillUsed)
            {
                ReleaseDx11TextEntry(it->second);
                it = backend.textEntries.erase(it);
            }
            else
            {
                ++it;
            }
        }

        for (const OverlayItem &item : items)
        {
            const OverlayConfig &config = item.config;
            Dx11TextEntry &entry = backend.textEntries[item.id];

            if (entry.cachedText != config.text ||
                entry.cachedFontSize != config.fontSize)
            {
                entry.cachedText = config.text;
                entry.cachedFontSize = config.fontSize;
                entry.dirty = true;
            }

            if (!entry.dirty)
                continue;

            std::vector<unsigned char> pixels;
            UINT width = 0;
            UINT height = 0;
            std::wstring faceName;
            if (!RenderOverlayTextBitmap(
                    config.text,
                    config.fontSize,
                    pixels,
                    width,
                    height,
                    faceName))
            {
                if (!g_renderer.drawErrorLogged)
                {
                    logger.Warn("Failed to rasterize overlay text with GDI");
                    g_renderer.drawErrorLogged = true;
                }
                continue;
            }

            if (!EnsureDx11TextResources(
                    backend,
                    entry,
                    pixels,
                    width,
                    height))
            {
                continue;
            }

            if (!g_renderer.fontLogged)
            {
                const std::string faceUtf8 = WideToUtf8(faceName.c_str());
                logger.Info(
                    "DX11 overlay text uses font '%s' at %.1fpx, bitmap %ux%u",
                    faceUtf8.c_str(),
                    config.fontSize,
                    static_cast<unsigned int>(width),
                    static_cast<unsigned int>(height));
                g_renderer.fontLogged = true;
            }

            entry.dirty = false;
        }

        if (!g_renderer.frameInfoLogged)
        {
            logger.Info(
                "DX11 overlay back buffer %ux%u, %zu visible text item(s)",
                static_cast<unsigned int>(backend.bufferWidth),
                static_cast<unsigned int>(backend.bufferHeight),
                items.size());
            g_renderer.frameInfoLogged = true;
        }

        ID3D11DeviceContext *context = backend.context;

        ID3D11RenderTargetView *savedRtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
        ID3D11DepthStencilView *savedDsv = nullptr;
        context->OMGetRenderTargets(
            D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,
            savedRtvs,
            &savedDsv);

        ID3D11BlendState *savedBlend = nullptr;
        FLOAT savedBlendFactor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        UINT savedSampleMask = 0xFFFFFFFFu;
        context->OMGetBlendState(&savedBlend, savedBlendFactor, &savedSampleMask);

        ID3D11DepthStencilState *savedDepthStencil = nullptr;
        UINT savedStencilRef = 0;
        context->OMGetDepthStencilState(&savedDepthStencil, &savedStencilRef);

        ID3D11RasterizerState *savedRasterizer = nullptr;
        context->RSGetState(&savedRasterizer);

        UINT viewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        D3D11_VIEWPORT savedViewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE] = {};
        context->RSGetViewports(&viewportCount, savedViewports);

        UINT scissorCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        D3D11_RECT savedScissors[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE] = {};
        context->RSGetScissorRects(&scissorCount, savedScissors);

        ID3D11InputLayout *savedInputLayout = nullptr;
        context->IAGetInputLayout(&savedInputLayout);

        D3D11_PRIMITIVE_TOPOLOGY savedTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        context->IAGetPrimitiveTopology(&savedTopology);

        ID3D11VertexShader *savedVertexShader = nullptr;
        context->VSGetShader(&savedVertexShader, nullptr, nullptr);

        ID3D11PixelShader *savedPixelShader = nullptr;
        context->PSGetShader(&savedPixelShader, nullptr, nullptr);

        ID3D11GeometryShader *savedGeometryShader = nullptr;
        context->GSGetShader(&savedGeometryShader, nullptr, nullptr);

        ID3D11HullShader *savedHullShader = nullptr;
        context->HSGetShader(&savedHullShader, nullptr, nullptr);

        ID3D11DomainShader *savedDomainShader = nullptr;
        context->DSGetShader(&savedDomainShader, nullptr, nullptr);

        ID3D11ComputeShader *savedComputeShader = nullptr;
        context->CSGetShader(&savedComputeShader, nullptr, nullptr);

        ID3D11ShaderResourceView *savedSrv = nullptr;
        context->PSGetShaderResources(0, 1, &savedSrv);

        ID3D11SamplerState *savedSampler = nullptr;
        context->PSGetSamplers(0, 1, &savedSampler);

        ID3D11Buffer *savedVsConstantBuffer = nullptr;
        context->VSGetConstantBuffers(0, 1, &savedVsConstantBuffer);

        ID3D11Buffer *savedPsConstantBuffer = nullptr;
        context->PSGetConstantBuffers(0, 1, &savedPsConstantBuffer);

        ID3D11RenderTargetView *overlayRtv = backend.rtv;
        context->OMSetRenderTargets(1, &overlayRtv, nullptr);
        context->OMSetBlendState(backend.blendState, nullptr, 0xFFFFFFFFu);
        context->OMSetDepthStencilState(backend.depthStencilState, 0);
        context->RSSetState(backend.rasterizerState);

        D3D11_VIEWPORT viewport{};
        viewport.TopLeftX = 0.0f;
        viewport.TopLeftY = 0.0f;
        viewport.Width = static_cast<float>(backend.bufferWidth);
        viewport.Height = static_cast<float>(backend.bufferHeight);
        viewport.MinDepth = 0.0f;
        viewport.MaxDepth = 1.0f;
        context->RSSetViewports(1, &viewport);

        context->IASetInputLayout(nullptr);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(backend.vertexShader, nullptr, 0);
        context->PSSetShader(backend.pixelShader, nullptr, 0);
        context->GSSetShader(nullptr, nullptr, 0);
        context->HSSetShader(nullptr, nullptr, 0);
        context->DSSetShader(nullptr, nullptr, 0);
        context->CSSetShader(nullptr, nullptr, 0);

        ID3D11SamplerState *overlaySampler = backend.samplerState;
        context->PSSetSamplers(0, 1, &overlaySampler);
        ID3D11Buffer *overlayConstantBuffer = backend.constantBuffer;
        context->VSSetConstantBuffers(0, 1, &overlayConstantBuffer);
        context->PSSetConstantBuffers(0, 1, &overlayConstantBuffer);

        bool drewAny = false;
        HRESULT drawResult = S_OK;
        for (const OverlayItem &item : items)
        {
            auto entryIt = backend.textEntries.find(item.id);
            if (entryIt == backend.textEntries.end())
                continue;

            Dx11TextEntry &entry = entryIt->second;
            if (entry.srv == nullptr || entry.width == 0 || entry.height == 0)
                continue;

            const OverlayConfig &config = item.config;
            OverlayConstants constants{};
            constants.rect[0] = config.x;
            constants.rect[1] = config.y;
            constants.rect[2] = static_cast<float>(entry.width);
            constants.rect[3] = static_cast<float>(entry.height);
            constants.color[0] = config.red;
            constants.color[1] = config.green;
            constants.color[2] = config.blue;
            constants.color[3] = config.alpha;
            constants.viewport[0] = static_cast<float>(backend.bufferWidth);
            constants.viewport[1] = static_cast<float>(backend.bufferHeight);

            D3D11_MAPPED_SUBRESOURCE mapped{};
            const HRESULT hr = context->Map(
                backend.constantBuffer,
                0,
                D3D11_MAP_WRITE_DISCARD,
                0,
                &mapped);
            if (FAILED(hr) || mapped.pData == nullptr)
            {
                drawResult = FAILED(hr) ? hr : E_FAIL;
                break;
            }
            std::memcpy(mapped.pData, &constants, sizeof(constants));
            context->Unmap(backend.constantBuffer, 0);

            ID3D11ShaderResourceView *overlaySrv = entry.srv;
            context->PSSetShaderResources(0, 1, &overlaySrv);
            context->Draw(6, 0);
            drewAny = true;
        }

        context->OMSetRenderTargets(
            D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,
            savedRtvs,
            savedDsv);
        context->OMSetBlendState(savedBlend, savedBlendFactor, savedSampleMask);
        context->OMSetDepthStencilState(savedDepthStencil, savedStencilRef);
        context->RSSetState(savedRasterizer);
        context->RSSetViewports(viewportCount, savedViewports);
        context->RSSetScissorRects(scissorCount, savedScissors);
        context->IASetInputLayout(savedInputLayout);
        context->IASetPrimitiveTopology(savedTopology);
        context->VSSetShader(savedVertexShader, nullptr, 0);
        context->PSSetShader(savedPixelShader, nullptr, 0);
        context->GSSetShader(savedGeometryShader, nullptr, 0);
        context->HSSetShader(savedHullShader, nullptr, 0);
        context->DSSetShader(savedDomainShader, nullptr, 0);
        context->CSSetShader(savedComputeShader, nullptr, 0);
        context->PSSetShaderResources(0, 1, &savedSrv);
        context->PSSetSamplers(0, 1, &savedSampler);
        context->VSSetConstantBuffers(0, 1, &savedVsConstantBuffer);
        context->PSSetConstantBuffers(0, 1, &savedPsConstantBuffer);

        for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
            SafeRelease(savedRtvs[i]);
        SafeRelease(savedDsv);
        SafeRelease(savedBlend);
        SafeRelease(savedDepthStencil);
        SafeRelease(savedRasterizer);
        SafeRelease(savedInputLayout);
        SafeRelease(savedVertexShader);
        SafeRelease(savedPixelShader);
        SafeRelease(savedGeometryShader);
        SafeRelease(savedHullShader);
        SafeRelease(savedDomainShader);
        SafeRelease(savedComputeShader);
        SafeRelease(savedSrv);
        SafeRelease(savedSampler);
        SafeRelease(savedVsConstantBuffer);
        SafeRelease(savedPsConstantBuffer);

        if (!drewAny)
            return drawResult != S_OK ? drawResult : E_FAIL;

        if (!g_renderer.drawResultLogged)
        {
            logger.Info("DX11 overlay first draw submitted");
            g_renderer.drawResultLogged = true;
        }

        return S_OK;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE GetDx12SrvCpuHandle(
        const Dx12Backend &backend,
        UINT slot)
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = backend.srvCpuHandle;
        handle.ptr += static_cast<SIZE_T>(slot) * backend.srvDescriptorSize;
        return handle;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE GetDx12SrvGpuHandle(
        const Dx12Backend &backend,
        UINT slot)
    {
        D3D12_GPU_DESCRIPTOR_HANDLE handle = backend.srvGpuHandle;
        handle.ptr += static_cast<UINT64>(slot) * backend.srvDescriptorSize;
        return handle;
    }

    UINT AllocateDx12SrvSlot(const Dx12Backend &backend)
    {
        bool used[kMaxDx12TextItems] = {};
        for (const auto &item : backend.textEntries)
        {
            const UINT slot = item.second.srvSlot;
            if (slot < kMaxDx12TextItems)
                used[slot] = true;
        }

        for (UINT slot = 0; slot < kMaxDx12TextItems; ++slot)
        {
            if (!used[slot])
                return slot;
        }
        return kInvalidSrvSlot;
    }

    bool EnsureDx12TextResources(
        Dx12Backend &backend,
        Dx12TextEntry &entry,
        UINT srvSlot,
        const std::vector<unsigned char> &pixels,
        UINT width,
        UINT height)
    {
        Logger &logger = GetOverlayLogger();

        if (entry.texture == nullptr ||
            entry.upload == nullptr ||
            entry.width != width ||
            entry.height != height)
        {
            SafeRelease(entry.upload);
            SafeRelease(entry.texture);
            entry.width = 0;
            entry.height = 0;
            entry.uploadRowPitch = 0;
            entry.state = D3D12_RESOURCE_STATE_COMMON;

            const UINT rowPitch =
                (width * 4 + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) &
                ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
            const UINT64 uploadSize =
                static_cast<UINT64>(rowPitch) * static_cast<UINT64>(height);

            D3D12_RESOURCE_DESC textureDescription{};
            textureDescription.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            textureDescription.Width = width;
            textureDescription.Height = height;
            textureDescription.DepthOrArraySize = 1;
            textureDescription.MipLevels = 1;
            textureDescription.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            textureDescription.SampleDesc.Count = 1;
            textureDescription.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
            textureDescription.Flags = D3D12_RESOURCE_FLAG_NONE;

            D3D12_HEAP_PROPERTIES defaultHeap{};
            defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;

            HRESULT hr = backend.device->CreateCommittedResource(
                &defaultHeap,
                D3D12_HEAP_FLAG_NONE,
                &textureDescription,
                D3D12_RESOURCE_STATE_COPY_DEST,
                nullptr,
                __uuidof(ID3D12Resource),
                reinterpret_cast<void **>(&entry.texture));
            if (FAILED(hr) || entry.texture == nullptr)
            {
                if (!g_renderer.dx12BackendErrorLogged)
                {
                    logger.Warn(
                        "Failed to create Direct3D 12 text texture (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.dx12BackendErrorLogged = true;
                }
                return false;
            }

            D3D12_RESOURCE_DESC uploadDescription{};
            uploadDescription.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            uploadDescription.Width = uploadSize;
            uploadDescription.Height = 1;
            uploadDescription.DepthOrArraySize = 1;
            uploadDescription.MipLevels = 1;
            uploadDescription.Format = DXGI_FORMAT_UNKNOWN;
            uploadDescription.SampleDesc.Count = 1;
            uploadDescription.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            uploadDescription.Flags = D3D12_RESOURCE_FLAG_NONE;

            D3D12_HEAP_PROPERTIES uploadHeap{};
            uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;

            hr = backend.device->CreateCommittedResource(
                &uploadHeap,
                D3D12_HEAP_FLAG_NONE,
                &uploadDescription,
                D3D12_RESOURCE_STATE_GENERIC_READ,
                nullptr,
                __uuidof(ID3D12Resource),
                reinterpret_cast<void **>(&entry.upload));
            if (FAILED(hr) || entry.upload == nullptr)
            {
                if (!g_renderer.dx12BackendErrorLogged)
                {
                    logger.Warn(
                        "Failed to create Direct3D 12 text upload buffer (HRESULT 0x%08lX)",
                        static_cast<unsigned long>(hr));
                    g_renderer.dx12BackendErrorLogged = true;
                }
                SafeRelease(entry.texture);
                return false;
            }

            entry.width = width;
            entry.height = height;
            entry.uploadRowPitch = rowPitch;
            entry.state = D3D12_RESOURCE_STATE_COPY_DEST;
            entry.srvSlot = srvSlot;

            D3D12_SHADER_RESOURCE_VIEW_DESC viewDescription{};
            viewDescription.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            viewDescription.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            viewDescription.Shader4ComponentMapping =
                D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            viewDescription.Texture2D.MipLevels = 1;
            viewDescription.Texture2D.MostDetailedMip = 0;
            backend.device->CreateShaderResourceView(
                entry.texture,
                &viewDescription,
                GetDx12SrvCpuHandle(backend, srvSlot));
        }

        D3D12_RANGE readRange{0, 0};
        void *mapped = nullptr;
        const HRESULT mapStatus = entry.upload->Map(
            0,
            &readRange,
            &mapped);
        if (FAILED(mapStatus) || mapped == nullptr)
            return false;

        unsigned char *destination = static_cast<unsigned char *>(mapped);
        for (UINT row = 0; row < height; ++row)
        {
            std::memcpy(
                destination + static_cast<std::size_t>(row) * entry.uploadRowPitch,
                pixels.data() + static_cast<std::size_t>(row) * width * 4,
                static_cast<std::size_t>(width) * 4);
        }
        entry.upload->Unmap(0, nullptr);
        return true;
    }

    UINT GetDx12BackBufferIndex(IDXGISwapChain *swapChain)
    {
        IDXGISwapChain3 *swapChain3 = nullptr;
        if (FAILED(swapChain->QueryInterface(
                __uuidof(IDXGISwapChain3),
                reinterpret_cast<void **>(&swapChain3))) ||
            swapChain3 == nullptr)
        {
            return 0;
        }

        const UINT index = swapChain3->GetCurrentBackBufferIndex();
        swapChain3->Release();
        return index;
    }

    HRESULT RenderDx12Overlay(
        IDXGISwapChain *swapChain,
        const std::vector<OverlayItem> &items)
    {
        Dx12Backend &backend = g_renderer.dx12;
        Logger &logger = GetOverlayLogger();
        if (backend.device == nullptr ||
            backend.commandList == nullptr ||
            backend.pipelineState == nullptr ||
            backend.rootSignature == nullptr ||
            backend.queue == nullptr ||
            backend.fence == nullptr ||
            backend.rtvHeap == nullptr ||
            backend.srvHeap == nullptr)
        {
            return E_FAIL;
        }

        const UINT frameIndex = GetDx12BackBufferIndex(swapChain);
        if (frameIndex >= kMaxDx12Frames)
        {
            if (!g_renderer.frameInfoLogged)
            {
                logger.Warn(
                    "DX12 swap chain back buffer index %u exceeds overlay limit",
                    static_cast<unsigned int>(frameIndex));
                g_renderer.frameInfoLogged = true;
            }
            return E_FAIL;
        }

        Dx12Frame &frame = backend.frames[frameIndex];
        if (frame.resource == nullptr)
        {
            ID3D12Resource *backBuffer = nullptr;
            const HRESULT bufferStatus = swapChain->GetBuffer(
                frameIndex,
                __uuidof(ID3D12Resource),
                reinterpret_cast<void **>(&backBuffer));
            if (FAILED(bufferStatus) || backBuffer == nullptr)
            {
                logger.Warn(
                    "Failed to get Direct3D 12 back buffer %u (HRESULT 0x%08lX)",
                    static_cast<unsigned int>(frameIndex),
                    static_cast<unsigned long>(bufferStatus));
                return E_FAIL;
            }

            const D3D12_RESOURCE_DESC bufferDescription = backBuffer->GetDesc();
            backend.bufferWidth = static_cast<UINT>(bufferDescription.Width);
            backend.bufferHeight = bufferDescription.Height;
            frame.resource = backBuffer;

            D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
                backend.rtvHeap->GetCPUDescriptorHandleForHeapStart();
            rtvHandle.ptr +=
                static_cast<SIZE_T>(frameIndex) * backend.rtvDescriptorSize;
            backend.device->CreateRenderTargetView(
                backBuffer,
                nullptr,
                rtvHandle);
        }

        // Release cached textures for text instances that no longer exist.
        bool hasStaleEntries = false;
        for (const auto &item : backend.textEntries)
        {
            bool stillUsed = false;
            for (const OverlayItem &overlayItem : items)
            {
                if (overlayItem.id == item.first)
                {
                    stillUsed = true;
                    break;
                }
            }
            if (!stillUsed)
            {
                hasStaleEntries = true;
                break;
            }
        }

        if (hasStaleEntries)
        {
            if (!WaitForDx12Gpu())
            {
                logger.Warn(
                    "Timed out waiting for Direct3D 12 GPU before releasing text resources");
                return E_FAIL;
            }

            for (auto it = backend.textEntries.begin();
                 it != backend.textEntries.end();)
            {
                bool stillUsed = false;
                for (const OverlayItem &overlayItem : items)
                {
                    if (overlayItem.id == it->first)
                    {
                        stillUsed = true;
                        break;
                    }
                }

                if (!stillUsed)
                {
                    ReleaseDx12TextEntry(it->second);
                    it = backend.textEntries.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }

        for (const OverlayItem &item : items)
        {
            const OverlayConfig &config = item.config;
            auto emplaceResult =
                backend.textEntries.emplace(item.id, Dx12TextEntry{});
            Dx12TextEntry &entry = emplaceResult.first->second;

            if (emplaceResult.second)
            {
                entry.srvSlot = AllocateDx12SrvSlot(backend);
                if (entry.srvSlot == kInvalidSrvSlot)
                {
                    backend.textEntries.erase(emplaceResult.first);
                    if (!g_renderer.dx12TextLimitLogged)
                    {
                        logger.Warn(
                            "Direct3D 12 text overlay item limit (%u) reached; extra text skipped",
                            static_cast<unsigned int>(kMaxDx12TextItems));
                        g_renderer.dx12TextLimitLogged = true;
                    }
                    continue;
                }
            }

            if (entry.cachedText != config.text ||
                entry.cachedFontSize != config.fontSize)
            {
                entry.cachedText = config.text;
                entry.cachedFontSize = config.fontSize;
                entry.dirty = true;
            }

            if (!entry.dirty)
                continue;

            std::vector<unsigned char> pixels;
            UINT width = 0;
            UINT height = 0;
            std::wstring faceName;
            if (!RenderOverlayTextBitmap(
                    config.text,
                    config.fontSize,
                    pixels,
                    width,
                    height,
                    faceName))
            {
                if (!g_renderer.drawErrorLogged)
                {
                    logger.Warn("Failed to rasterize overlay text with GDI");
                    g_renderer.drawErrorLogged = true;
                }
                continue;
            }

            if (!WaitForDx12Gpu())
            {
                logger.Warn(
                    "Timed out waiting for Direct3D 12 GPU before text upload");
                return E_FAIL;
            }

            if (!EnsureDx12TextResources(
                    backend,
                    entry,
                    entry.srvSlot,
                    pixels,
                    width,
                    height))
            {
                return E_FAIL;
            }

            if (!g_renderer.fontLogged)
            {
                const std::string faceUtf8 = WideToUtf8(faceName.c_str());
                logger.Info(
                    "DX12 overlay text uses font '%s' at %.1fpx, bitmap %ux%u",
                    faceUtf8.c_str(),
                    config.fontSize,
                    static_cast<unsigned int>(width),
                    static_cast<unsigned int>(height));
                g_renderer.fontLogged = true;
            }
        }

        if (!WaitForDx12FenceValue(frame.fenceValue))
        {
            logger.Warn("Timed out waiting for Direct3D 12 frame %u",
                static_cast<unsigned int>(frameIndex));
            return E_FAIL;
        }

        ID3D12CommandAllocator *allocator = frame.commandAllocator;
        if (allocator == nullptr)
            return E_FAIL;

        HRESULT hr = allocator->Reset();
        if (FAILED(hr))
            return hr;
        hr = backend.commandList->Reset(allocator, backend.pipelineState);
        if (FAILED(hr))
            return hr;

        ID3D12GraphicsCommandList *commandList = backend.commandList;

        for (const OverlayItem &item : items)
        {
            auto entryIt = backend.textEntries.find(item.id);
            if (entryIt == backend.textEntries.end())
                continue;

            Dx12TextEntry &entry = entryIt->second;
            if (!entry.dirty)
                continue;
            if (entry.texture == nullptr || entry.upload == nullptr)
                continue;

            if (entry.state != D3D12_RESOURCE_STATE_COPY_DEST)
            {
                D3D12_RESOURCE_BARRIER uploadBarrier{};
                uploadBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                uploadBarrier.Transition.pResource = entry.texture;
                uploadBarrier.Transition.Subresource =
                    D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                uploadBarrier.Transition.StateBefore = entry.state;
                uploadBarrier.Transition.StateAfter =
                    D3D12_RESOURCE_STATE_COPY_DEST;
                commandList->ResourceBarrier(1, &uploadBarrier);
                entry.state = D3D12_RESOURCE_STATE_COPY_DEST;
            }

            D3D12_TEXTURE_COPY_LOCATION destination{};
            destination.pResource = entry.texture;
            destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            destination.SubresourceIndex = 0;

            D3D12_TEXTURE_COPY_LOCATION source{};
            source.pResource = entry.upload;
            source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            source.PlacedFootprint.Offset = 0;
            source.PlacedFootprint.Footprint.Format =
                DXGI_FORMAT_B8G8R8A8_UNORM;
            source.PlacedFootprint.Footprint.Width = entry.width;
            source.PlacedFootprint.Footprint.Height = entry.height;
            source.PlacedFootprint.Footprint.Depth = 1;
            source.PlacedFootprint.Footprint.RowPitch =
                entry.uploadRowPitch;

            commandList->CopyTextureRegion(
                &destination,
                0,
                0,
                0,
                &source,
                nullptr);

            D3D12_RESOURCE_BARRIER sampleBarrier{};
            sampleBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            sampleBarrier.Transition.pResource = entry.texture;
            sampleBarrier.Transition.Subresource =
                D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            sampleBarrier.Transition.StateBefore =
                D3D12_RESOURCE_STATE_COPY_DEST;
            sampleBarrier.Transition.StateAfter =
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            commandList->ResourceBarrier(1, &sampleBarrier);
            entry.state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            entry.dirty = false;
        }

        if (!g_renderer.frameInfoLogged)
        {
            logger.Info(
                "DX12 overlay frame %u, back buffer %ux%u, %zu visible text item(s)",
                static_cast<unsigned int>(frameIndex),
                static_cast<unsigned int>(backend.bufferWidth),
                static_cast<unsigned int>(backend.bufferHeight),
                items.size());
            g_renderer.frameInfoLogged = true;
        }

        D3D12_RESOURCE_BARRIER presentBarrier{};
        presentBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        presentBarrier.Transition.pResource = frame.resource;
        presentBarrier.Transition.Subresource =
            D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        presentBarrier.Transition.StateBefore =
            D3D12_RESOURCE_STATE_PRESENT;
        presentBarrier.Transition.StateAfter =
            D3D12_RESOURCE_STATE_RENDER_TARGET;
        commandList->ResourceBarrier(1, &presentBarrier);

        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
            backend.rtvHeap->GetCPUDescriptorHandleForHeapStart();
        rtvHandle.ptr +=
            static_cast<SIZE_T>(frameIndex) * backend.rtvDescriptorSize;
        commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

        D3D12_VIEWPORT viewport{};
        viewport.TopLeftX = 0.0f;
        viewport.TopLeftY = 0.0f;
        viewport.Width = static_cast<float>(backend.bufferWidth);
        viewport.Height = static_cast<float>(backend.bufferHeight);
        viewport.MinDepth = 0.0f;
        viewport.MaxDepth = 1.0f;
        commandList->RSSetViewports(1, &viewport);

        D3D12_RECT scissor{};
        scissor.left = 0;
        scissor.top = 0;
        scissor.right = static_cast<LONG>(backend.bufferWidth);
        scissor.bottom = static_cast<LONG>(backend.bufferHeight);
        commandList->RSSetScissorRects(1, &scissor);

        commandList->SetGraphicsRootSignature(backend.rootSignature);
        commandList->SetPipelineState(backend.pipelineState);
        ID3D12DescriptorHeap *heaps[1] = {backend.srvHeap};
        commandList->SetDescriptorHeaps(1, heaps);

        for (const OverlayItem &item : items)
        {
            auto entryIt = backend.textEntries.find(item.id);
            if (entryIt == backend.textEntries.end())
                continue;

            Dx12TextEntry &entry = entryIt->second;
            if (entry.texture == nullptr ||
                entry.srvSlot == kInvalidSrvSlot ||
                entry.width == 0 ||
                entry.height == 0)
            {
                continue;
            }

            commandList->SetGraphicsRootDescriptorTable(
                1,
                GetDx12SrvGpuHandle(backend, entry.srvSlot));

            const OverlayConfig &config = item.config;
            OverlayConstants constants{};
            constants.rect[0] = config.x;
            constants.rect[1] = config.y;
            constants.rect[2] = static_cast<float>(entry.width);
            constants.rect[3] = static_cast<float>(entry.height);
            constants.color[0] = config.red;
            constants.color[1] = config.green;
            constants.color[2] = config.blue;
            constants.color[3] = config.alpha;
            constants.viewport[0] = static_cast<float>(backend.bufferWidth);
            constants.viewport[1] = static_cast<float>(backend.bufferHeight);
            constants.viewport[2] = 0.0f;
            constants.viewport[3] = 0.0f;
            commandList->SetGraphicsRoot32BitConstants(
                0,
                12,
                &constants,
                0);

            commandList->IASetPrimitiveTopology(
                D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            commandList->DrawInstanced(6, 1, 0, 0);
        }

        presentBarrier.Transition.StateBefore =
            D3D12_RESOURCE_STATE_RENDER_TARGET;
        presentBarrier.Transition.StateAfter =
            D3D12_RESOURCE_STATE_PRESENT;
        commandList->ResourceBarrier(1, &presentBarrier);

        hr = commandList->Close();
        if (FAILED(hr))
            return hr;

        ID3D12CommandList *lists[1] = {commandList};
        backend.queue->ExecuteCommandLists(1, lists);

        const UINT64 signalValue = ++backend.nextFenceValue;
        const HRESULT signalStatus =
            backend.queue->Signal(backend.fence, signalValue);
        if (SUCCEEDED(signalStatus))
            frame.fenceValue = signalValue;

        if (!g_renderer.drawResultLogged)
        {
            logger.Info(
                "DX12 overlay first direct draw submitted (HRESULT 0x%08lX)",
                static_cast<unsigned long>(signalStatus));
            g_renderer.drawResultLogged = true;
        }

        // When the overlay uses its own queue we must finish before the game
        // presents. On the game's queue, command order already guarantees it.
        if (backend.ownsQueue && SUCCEEDED(signalStatus))
        {
            if (!WaitForDx12FenceValue(signalValue))
            {
                logger.Warn("Timed out waiting for Direct3D 12 overlay queue");
                return E_FAIL;
            }
        }

        return S_OK;
    }

    HRESULT RenderDx11Overlay(const std::vector<OverlayItem> &items)
    {
        if (g_renderer.dx11Target == nullptr)
            return E_FAIL;

        const D2D1_SIZE_F renderSize = g_renderer.dx11Target->GetSize();
        HRESULT lastStatus = S_OK;
        bool drewAny = false;
        for (const OverlayItem &item : items)
        {
            const OverlayConfig &config = item.config;
            if (renderSize.width <= config.x || renderSize.height <= config.y)
                continue;

            EnsureTextFormat(config.fontSize);
            if (g_renderer.textFormat == nullptr)
            {
                lastStatus = E_FAIL;
                continue;
            }

            const D2D1_RECT_F layoutRect = D2D1::RectF(
                config.x,
                config.y,
                renderSize.width,
                renderSize.height);

            const HRESULT drawStatus = DrawOverlayText(
                g_renderer.dx11Target,
                config,
                layoutRect);
            if (drawStatus == D2DERR_RECREATE_TARGET)
                return drawStatus;
            if (FAILED(drawStatus))
            {
                lastStatus = drawStatus;
                continue;
            }
            drewAny = true;
        }

        return drewAny || lastStatus == S_OK ? S_OK : lastStatus;
    }

    void RenderOverlay(IDXGISwapChain *swapChain)
    {
        if (swapChain == nullptr)
            return;

        const std::vector<OverlayItem> items = SnapshotVisibleItems();
        if (items.empty())
            return;

        bool needsTarget = g_renderer.swapChain != swapChain;
        if (!needsTarget)
        {
            if (g_renderer.swapChainIsDx12)
            {
                needsTarget =
                    g_renderer.dx12.pipelineState == nullptr ||
                    g_renderer.dx12.commandList == nullptr;
            }
            else if (g_renderer.dx11PureActive)
            {
                needsTarget = g_renderer.dx11.rtv == nullptr;
            }
            else
            {
                needsTarget = g_renderer.dx11Target == nullptr;
            }
        }

        if (needsTarget)
        {
            ReleaseRenderTargetResources();
            if (!CreateRenderTarget(swapChain))
                return;
        }

        HRESULT drawStatus = S_OK;
        if (g_renderer.swapChainIsDx12)
        {
            drawStatus = RenderDx12Overlay(swapChain, items);
        }
        else if (g_renderer.dx11PureActive)
        {
            drawStatus = RenderDx11PureOverlay(items);
        }
        else
        {
            drawStatus = RenderDx11Overlay(items);
        }

        if (drawStatus == D2DERR_RECREATE_TARGET)
            ReleaseRenderTargetResources();
    }

    HRESULT STDMETHODCALLTYPE DetourPresent(
        IDXGISwapChain *swapChain,
        UINT syncInterval,
        UINT flags)
    {
        if (!g_presentSeen.exchange(true))
        {
            GetOverlayLogger().Info(
                "IDXGISwapChain::Present called (first time)");
        }

        try
        {
            RenderOverlay(swapChain);
        }
        catch (...)
        {
            // Never let overlay failures break the game's Present call
        }

        const PresentFn original = g_presentHook.GetOriginal<PresentFn>();
        if (original == nullptr)
            return E_FAIL;

        return original(swapChain, syncInterval, flags);
    }

    HRESULT STDMETHODCALLTYPE DetourPresent1(
        IDXGISwapChain1 *swapChain,
        UINT syncInterval,
        UINT presentFlags,
        const DXGI_PRESENT_PARAMETERS *presentParameters)
    {
        if (!g_present1Seen.exchange(true))
        {
            GetOverlayLogger().Info(
                "IDXGISwapChain1::Present1 called (first time)");
        }

        try
        {
            RenderOverlay(static_cast<IDXGISwapChain *>(swapChain));
        }
        catch (...)
        {
            // Never let overlay failures break the game's Present1 call
        }

        const Present1Fn original = g_present1Hook.GetOriginal<Present1Fn>();
        if (original == nullptr)
            return E_FAIL;

        return original(
            swapChain,
            syncInterval,
            presentFlags,
            presentParameters);
    }

    HRESULT STDMETHODCALLTYPE DetourResizeBuffers(
        IDXGISwapChain *swapChain,
        UINT bufferCount,
        UINT width,
        UINT height,
        DXGI_FORMAT newFormat,
        UINT swapChainFlags)
    {
        // Release the render target before resizing so the back buffer can be
        // released by DXGI.
        ReleaseRenderTargetResources();

        const ResizeBuffersFn original =
            g_resizeBuffersHook.GetOriginal<ResizeBuffersFn>();
        if (original == nullptr)
            return E_FAIL;

        return original(
            swapChain,
            bufferCount,
            width,
            height,
            newFormat,
            swapChainFlags);
    }

    HRESULT STDMETHODCALLTYPE DetourResizeBuffers1(
        IDXGISwapChain3 *swapChain,
        UINT bufferCount,
        UINT width,
        UINT height,
        DXGI_FORMAT newFormat,
        UINT swapChainFlags,
        const UINT *nodeMask,
        IUnknown *const *presentQueue)
    {
        ReleaseRenderTargetResources();

        const ResizeBuffers1Fn original =
            g_resizeBuffers1Hook.GetOriginal<ResizeBuffers1Fn>();
        if (original == nullptr)
            return E_FAIL;

        return original(
            swapChain,
            bufferCount,
            width,
            height,
            newFormat,
            swapChainFlags,
            nodeMask,
            presentQueue);
    }

    void STDMETHODCALLTYPE DetourExecuteCommandLists(
        ID3D12CommandQueue *queue,
        UINT numCommandLists,
        ID3D12CommandList *const *commandLists)
    {
        UpdateCapturedQueue(queue);

        const ExecuteCommandListsFn original =
            g_executeCommandListsHook.GetOriginal<ExecuteCommandListsFn>();
        if (original != nullptr)
            original(queue, numCommandLists, commandLists);
    }

    bool CreateDummySwapChain(DummySwapChain &dummy)
    {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        const wchar_t *className = L"ControlPluginSDK_OverlayDummyWindow";

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = DefWindowProcW;
        windowClass.hInstance = instance;
        windowClass.lpszClassName = className;

        RegisterClassExW(&windowClass);

        dummy.instance = instance;
        dummy.window = CreateWindowExW(
            0,
            className,
            L"",
            WS_OVERLAPPEDWINDOW,
            0,
            0,
            1,
            1,
            nullptr,
            nullptr,
            instance,
            nullptr);

        if (dummy.window == nullptr)
            return false;

        DXGI_SWAP_CHAIN_DESC description{};
        description.BufferCount = 1;
        description.BufferDesc.Width = 1;
        description.BufferDesc.Height = 1;
        description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.OutputWindow = dummy.window;
        description.SampleDesc.Count = 1;
        description.Windowed = TRUE;
        description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        const D3D_FEATURE_LEVEL featureLevels[] = {
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_0};

        D3D_FEATURE_LEVEL selectedLevel = D3D_FEATURE_LEVEL_11_0;

        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            0,
            featureLevels,
            2,
            D3D11_SDK_VERSION,
            &description,
            &dummy.swapChain,
            &dummy.device,
            &selectedLevel,
            &dummy.context);

        if (FAILED(hr) || dummy.swapChain == nullptr)
        {
            SafeRelease(dummy.swapChain);
            SafeRelease(dummy.context);
            SafeRelease(dummy.device);

            description.OutputWindow = dummy.window;
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr,
                D3D_DRIVER_TYPE_WARP,
                nullptr,
                0,
                featureLevels,
                2,
                D3D11_SDK_VERSION,
                &description,
                &dummy.swapChain,
                &dummy.device,
                &selectedLevel,
                &dummy.context);
        }

        return SUCCEEDED(hr) && dummy.swapChain != nullptr;
    }

    void DestroyDummySwapChain(DummySwapChain &dummy)
    {
        SafeRelease(dummy.swapChain);
        SafeRelease(dummy.context);
        SafeRelease(dummy.device);

        if (dummy.window != nullptr)
        {
            DestroyWindow(dummy.window);
            dummy.window = nullptr;
        }

        if (dummy.instance != nullptr)
        {
            UnregisterClassW(
                L"ControlPluginSDK_OverlayDummyWindow",
                dummy.instance);
            dummy.instance = nullptr;
        }
    }

    bool ResolveD3D12ExecuteCommandLists(void *&outAddress)
    {
        outAddress = nullptr;

        ID3D12Device *device = nullptr;
        const HRESULT deviceStatus = D3D12CreateDevice(
            nullptr,
            D3D_FEATURE_LEVEL_11_0,
            __uuidof(ID3D12Device),
            reinterpret_cast<void **>(&device));
        if (FAILED(deviceStatus) || device == nullptr)
            return false;

        D3D12_COMMAND_QUEUE_DESC description{};
        description.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        description.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

        ID3D12CommandQueue *queue = nullptr;
        const HRESULT queueStatus = device->CreateCommandQueue(
            &description,
            __uuidof(ID3D12CommandQueue),
            reinterpret_cast<void **>(&queue));
        if (FAILED(queueStatus) || queue == nullptr)
        {
            device->Release();
            return false;
        }

        void **vtable = *reinterpret_cast<void ***>(queue);
        if (vtable != nullptr)
            outAddress = vtable[10]; // ID3D12CommandQueue::ExecuteCommandLists

        queue->Release();
        device->Release();
        return outAddress != nullptr;
    }
}

bool TextOverlay::InstallHooks()
{
    if (g_hooksInstalled.load())
        return true;

    Logger &logger = GetOverlayLogger();

    DummySwapChain dummy;
    if (!CreateDummySwapChain(dummy))
    {
        logger.Error("Failed to create a dummy swap chain for overlay hooking");
        DestroyDummySwapChain(dummy);
        return false;
    }

    void **vtable = *reinterpret_cast<void ***>(dummy.swapChain);
    if (vtable == nullptr)
    {
        logger.Error("Dummy swap chain returned an invalid vtable");
        DestroyDummySwapChain(dummy);
        return false;
    }

    // IDXGISwapChain vtable indices (dxgi.h / dxgi1_2.h / dxgi1_4.h):
    // 8  = IDXGISwapChain::Present
    // 13 = IDXGISwapChain::ResizeBuffers
    // 22 = IDXGISwapChain1::Present1
    // 39 = IDXGISwapChain3::ResizeBuffers1
    void *presentAddress = vtable[8];
    void *resizeBuffersAddress = vtable[13];
    void *present1Address = vtable[22];
    void *resizeBuffers1Address = vtable[39];

    DestroyDummySwapChain(dummy);

    // Capturing the game's Direct3D 12 command queue is optional: if it fails
    // the overlay still works using its own queue and a fence wait.
    void *executeCommandListsAddress = nullptr;
    if (ResolveD3D12ExecuteCommandLists(executeCommandListsAddress))
    {
        if (!g_executeCommandListsHook.CreateAndEnable(
                executeCommandListsAddress,
                reinterpret_cast<void *>(&DetourExecuteCommandLists)))
        {
            logger.Warn(
                "Failed to hook ID3D12CommandQueue::ExecuteCommandLists at %p: %s",
                executeCommandListsAddress,
                g_executeCommandListsHook.GetLastStatusString());
        }
    }
    else
    {
        logger.Warn("Direct3D 12 command queue address could not be resolved");
    }

    if (!g_presentHook.CreateAndEnable(
            presentAddress,
            reinterpret_cast<void *>(&DetourPresent)))
    {
        logger.Error(
            "Failed to hook IDXGISwapChain::Present at %p: %s",
            presentAddress,
            g_presentHook.GetLastStatusString());
        g_executeCommandListsHook.Remove();
        return false;
    }

    if (!g_present1Hook.CreateAndEnable(
            present1Address,
            reinterpret_cast<void *>(&DetourPresent1)))
    {
        logger.Error(
            "Failed to hook IDXGISwapChain1::Present1 at %p: %s",
            present1Address,
            g_present1Hook.GetLastStatusString());
        g_presentHook.Remove();
        g_executeCommandListsHook.Remove();
        return false;
    }

    if (!g_resizeBuffersHook.CreateAndEnable(
            resizeBuffersAddress,
            reinterpret_cast<void *>(&DetourResizeBuffers)))
    {
        logger.Error(
            "Failed to hook IDXGISwapChain::ResizeBuffers at %p: %s",
            resizeBuffersAddress,
            g_resizeBuffersHook.GetLastStatusString());
        g_present1Hook.Remove();
        g_presentHook.Remove();
        g_executeCommandListsHook.Remove();
        return false;
    }

    if (!g_resizeBuffers1Hook.CreateAndEnable(
            resizeBuffers1Address,
            reinterpret_cast<void *>(&DetourResizeBuffers1)))
    {
        logger.Error(
            "Failed to hook IDXGISwapChain3::ResizeBuffers1 at %p: %s",
            resizeBuffers1Address,
            g_resizeBuffers1Hook.GetLastStatusString());
        g_resizeBuffersHook.Remove();
        g_present1Hook.Remove();
        g_presentHook.Remove();
        g_executeCommandListsHook.Remove();
        return false;
    }

    g_hooksInstalled.store(true);
    logger.Info("DirectX 11/12 text overlay hooks installed");
    return true;
}

void TextOverlay::RemoveHooks()
{
    g_presentHook.Remove();
    g_present1Hook.Remove();
    g_resizeBuffersHook.Remove();
    g_resizeBuffers1Hook.Remove();
    g_executeCommandListsHook.Remove();

    ReleaseAllResources();

    ReleaseCapturedQueue();

    g_presentSeen.store(false);
    g_present1Seen.store(false);
    g_hooksInstalled.store(false);
}

TextOverlay::Text::Text()
    : m_id(CreateTextConfig())
{
}

TextOverlay::Text::Text(std::uint64_t id)
    : m_id(id)
{
}

TextOverlay::Text::~Text()
{
    DestroyTextConfig(m_id);
}

TextOverlay::Text::Text(Text &&other) noexcept
    : m_id(other.m_id)
{
    other.m_id = 0;
}

TextOverlay::Text &TextOverlay::Text::operator=(Text &&other) noexcept
{
    if (this == &other)
        return *this;

    DestroyTextConfig(m_id);
    m_id = other.m_id;
    other.m_id = 0;
    return *this;
}

void TextOverlay::Text::SetText(const char *text)
{
    if (m_id == 0)
        return;

    SetConfigText(m_id, text);
}

void TextOverlay::Text::SetText(const std::string &text)
{
    if (m_id == 0)
        return;

    SetConfigText(m_id, text.c_str());
}

void TextOverlay::Text::SetVisible(bool visible)
{
    if (m_id == 0)
        return;

    SetConfigVisible(m_id, visible);
}

bool TextOverlay::Text::IsVisible() const
{
    if (m_id == 0)
        return false;

    return GetConfigVisible(m_id);
}

void TextOverlay::Text::SetPosition(float x, float y)
{
    if (m_id == 0)
        return;

    SetConfigPosition(m_id, x, y);
}

void TextOverlay::Text::SetFontSize(float fontSize)
{
    if (m_id == 0)
        return;

    SetConfigFontSize(m_id, fontSize);
}

void TextOverlay::Text::SetColor(
    float red,
    float green,
    float blue,
    float alpha)
{
    if (m_id == 0)
        return;

    SetConfigColor(m_id, red, green, blue, alpha);
}

void TextOverlay::SetText(const char *text)
{
    SetConfigText(0, text);
}

void TextOverlay::SetText(const std::string &text)
{
    SetConfigText(0, text.c_str());
}

void TextOverlay::SetVisible(bool visible)
{
    SetConfigVisible(0, visible);
}

bool TextOverlay::IsVisible()
{
    return GetConfigVisible(0);
}

void TextOverlay::SetPosition(float x, float y)
{
    SetConfigPosition(0, x, y);
}

void TextOverlay::SetFontSize(float fontSize)
{
    SetConfigFontSize(0, fontSize);
}

void TextOverlay::SetColor(
    float red,
    float green,
    float blue,
    float alpha)
{
    SetConfigColor(0, red, green, blue, alpha);
}

// Registration lives with the module itself.
HOOK_REGISTER(TextOverlay)
