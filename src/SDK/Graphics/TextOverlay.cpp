#include "SDK/Graphics/TextOverlay.h"

#include "SDK/Core/ControlSDK.h"
#include "SDK/Core/Logger.h"
#include "SDK/Hook/Hook.h"

#include <windows.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <d3d11.h>
#include <d3d11on12.h>
#include <d3d12.h>
#include <dwrite.h>
#include <dxgi.h>
#include <dxgi1_4.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>

namespace
{
    constexpr UINT kMaxDx12Frames = 8;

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

    struct Dx12Frame
    {
        ID3D12Resource *resource = nullptr;
        ID3D11Texture2D *wrappedTexture = nullptr;
        ID2D1Bitmap1 *bitmap = nullptr;
    };

    struct Dx12Backend
    {
        ID3D12Device *device = nullptr;
        ID3D12CommandQueue *queue = nullptr;
        bool ownsQueue = false;
        ID3D11Device *device11 = nullptr;
        ID3D11DeviceContext *context11 = nullptr;
        ID3D11On12Device *device11on12 = nullptr;
        ID2D1Device *d2dDevice = nullptr;
        ID2D1DeviceContext *d2dContext = nullptr;
        ID3D12Fence *fence = nullptr;
        HANDLE fenceEvent = nullptr;
        UINT64 fenceValue = 0;
        Dx12Frame frames[kMaxDx12Frames];
    };

    struct OverlayRenderer
    {
        ID2D1Factory1 *d2dFactory = nullptr;
        IDWriteFactory *dwriteFactory = nullptr;
        IDWriteTextFormat *textFormat = nullptr;
        ID2D1RenderTarget *dx11Target = nullptr;
        IDXGISwapChain *swapChain = nullptr;
        bool swapChainIsDx12 = false;
        Dx12Backend dx12;
        float textFormatSize = 0.0f;
        DXGI_FORMAT swapChainFormat = DXGI_FORMAT_UNKNOWN;
        bool unsupportedSwapChainLogged = false;
        bool factoryErrorLogged = false;
        bool dx12BackendErrorLogged = false;
        bool backendLogged = false;
        bool frameInfoLogged = false;
        bool drawResultLogged = false;
        bool textFormatErrorLogged = false;
        bool drawErrorLogged = false;
        bool fontLogged = false;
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

    std::mutex g_configMutex;
    OverlayConfig g_config;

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

    void ReleaseDx12Frames()
    {
        for (UINT i = 0; i < kMaxDx12Frames; ++i)
        {
            SafeRelease(g_renderer.dx12.frames[i].bitmap);
            SafeRelease(g_renderer.dx12.frames[i].wrappedTexture);
            SafeRelease(g_renderer.dx12.frames[i].resource);
        }
    }

    void ReleaseDx12Backend()
    {
        ReleaseDx12Frames();

        SafeRelease(g_renderer.dx12.d2dContext);
        SafeRelease(g_renderer.dx12.d2dDevice);
        SafeRelease(g_renderer.dx12.device11on12);
        SafeRelease(g_renderer.dx12.context11);
        SafeRelease(g_renderer.dx12.device11);

        if (g_renderer.dx12.fenceEvent != nullptr)
        {
            CloseHandle(g_renderer.dx12.fenceEvent);
            g_renderer.dx12.fenceEvent = nullptr;
        }
        SafeRelease(g_renderer.dx12.fence);
        SafeRelease(g_renderer.dx12.queue);
        SafeRelease(g_renderer.dx12.device);
        g_renderer.dx12.ownsQueue = false;
        g_renderer.dx12.fenceValue = 0;
    }

    void ReleaseRenderTargetResources()
    {
        SafeRelease(g_renderer.dx11Target);
        ReleaseDx12Frames();
        if (g_renderer.dx12.d2dContext != nullptr)
            g_renderer.dx12.d2dContext->SetTarget(nullptr);
        g_renderer.swapChain = nullptr;
        g_renderer.swapChainIsDx12 = false;
    }

    void ReleaseAllResources()
    {
        ReleaseRenderTargetResources();
        ReleaseDx12Backend();
        SafeRelease(g_renderer.textFormat);
        SafeRelease(g_renderer.dwriteFactory);
        SafeRelease(g_renderer.d2dFactory);
        g_renderer.textFormatSize = 0.0f;
        g_renderer.unsupportedSwapChainLogged = false;
        g_renderer.factoryErrorLogged = false;
        g_renderer.dx12BackendErrorLogged = false;
        g_renderer.backendLogged = false;
        g_renderer.frameInfoLogged = false;
        g_renderer.drawResultLogged = false;
        g_renderer.textFormatErrorLogged = false;
        g_renderer.drawErrorLogged = false;
        g_renderer.fontLogged = false;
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
            logger.Warn(
                "Failed to create Direct2D render target (HRESULT 0x%08lX)",
                static_cast<unsigned long>(targetStatus));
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

        hr = backend.device->CreateFence(
            0,
            D3D12_FENCE_FLAG_NONE,
            __uuidof(ID3D12Fence),
            reinterpret_cast<void **>(&backend.fence));
        if (FAILED(hr) || backend.fence == nullptr)
            return false;

        backend.fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        return backend.fenceEvent != nullptr;
    }

    bool EnsureDx12Backend(ID3D12Device *device)
    {
        Logger &logger = GetOverlayLogger();
        Dx12Backend &backend = g_renderer.dx12;

        if (backend.device != nullptr && backend.device == device &&
            backend.d2dContext != nullptr)
        {
            return true;
        }

        ReleaseDx12Backend();

        device->AddRef();
        backend.device = device;

        // Prefer the game's own direct queue so D3D11On12 work is submitted in
        // order after the game's frame and before the swap chain Present call.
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

        IUnknown *queues[1] = {
            static_cast<IUnknown *>(backend.queue)};
        const D3D_FEATURE_LEVEL featureLevels[] = {
            D3D_FEATURE_LEVEL_11_0};

        const HRESULT deviceStatus = D3D11On12CreateDevice(
            device,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            featureLevels,
            1,
            queues,
            1,
            0,
            &backend.device11,
            &backend.context11,
            nullptr);

        if (FAILED(deviceStatus) ||
            backend.device11 == nullptr ||
            backend.context11 == nullptr)
        {
            if (!g_renderer.dx12BackendErrorLogged)
            {
                logger.Warn(
                    "D3D11On12CreateDevice failed (HRESULT 0x%08lX)",
                    static_cast<unsigned long>(deviceStatus));
                g_renderer.dx12BackendErrorLogged = true;
            }
            ReleaseDx12Backend();
            return false;
        }

        const HRESULT on12Status = backend.device11->QueryInterface(
            __uuidof(ID3D11On12Device),
            reinterpret_cast<void **>(&backend.device11on12));
        if (FAILED(on12Status) || backend.device11on12 == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }

        IDXGIDevice *dxgiDevice = nullptr;
        const HRESULT dxgiStatus = backend.device11->QueryInterface(
            __uuidof(IDXGIDevice),
            reinterpret_cast<void **>(&dxgiDevice));
        if (FAILED(dxgiStatus) || dxgiDevice == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }

        const HRESULT d2dDeviceStatus =
            g_renderer.d2dFactory->CreateDevice(
                dxgiDevice,
                &backend.d2dDevice);
        dxgiDevice->Release();

        if (FAILED(d2dDeviceStatus) || backend.d2dDevice == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }

        const HRESULT contextStatus = backend.d2dDevice->CreateDeviceContext(
            D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
            &backend.d2dContext);
        if (FAILED(contextStatus) || backend.d2dContext == nullptr)
        {
            ReleaseDx12Backend();
            return false;
        }

        backend.d2dContext->SetTextAntialiasMode(
            D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }

    bool EnsureDx12Frame(
        IDXGISwapChain *swapChain,
        UINT frameIndex,
        ID2D1Bitmap1 *&outBitmap,
        ID3D11Texture2D *&outWrappedTexture)
    {
        if (frameIndex >= kMaxDx12Frames ||
            g_renderer.dx12.device11on12 == nullptr ||
            g_renderer.dx12.d2dContext == nullptr)
        {
            return false;
        }

        Dx12Frame &frame = g_renderer.dx12.frames[frameIndex];
        if (frame.bitmap != nullptr && frame.wrappedTexture != nullptr)
        {
            outBitmap = frame.bitmap;
            outWrappedTexture = frame.wrappedTexture;
            return true;
        }

        Logger &logger = GetOverlayLogger();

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
            return false;
        }

        D3D11_RESOURCE_FLAGS resourceFlags{};
        resourceFlags.BindFlags = D3D11_BIND_RENDER_TARGET;

        // At Present time the game's back buffer is normally in the PRESENT
        // state. Acquire/ReleaseWrappedResources transitions it into a D2D
        // render target and back to PRESENT before the real Present call.
        const HRESULT wrapStatus =
            g_renderer.dx12.device11on12->CreateWrappedResource(
                backBuffer,
                &resourceFlags,
                D3D12_RESOURCE_STATE_PRESENT,
                D3D12_RESOURCE_STATE_PRESENT,
                __uuidof(ID3D11Texture2D),
                reinterpret_cast<void **>(&frame.wrappedTexture));
        if (FAILED(wrapStatus) || frame.wrappedTexture == nullptr)
        {
            logger.Warn(
                "CreateWrappedResource failed (HRESULT 0x%08lX)",
                static_cast<unsigned long>(wrapStatus));
            backBuffer->Release();
            return false;
        }

        IDXGISurface *surface = nullptr;
        const HRESULT surfaceStatus = frame.wrappedTexture->QueryInterface(
            __uuidof(IDXGISurface),
            reinterpret_cast<void **>(&surface));
        if (FAILED(surfaceStatus) || surface == nullptr)
        {
            logger.Warn(
                "Failed to query IDXGISurface from wrapped texture (HRESULT 0x%08lX)",
                static_cast<unsigned long>(surfaceStatus));
            SafeRelease(frame.wrappedTexture);
            backBuffer->Release();
            return false;
        }

        D2D1_BITMAP_PROPERTIES1 bitmapProperties{};
        bitmapProperties.pixelFormat = D2D1::PixelFormat(
            g_renderer.swapChainFormat,
            D2D1_ALPHA_MODE_PREMULTIPLIED);
        bitmapProperties.dpiX = 96.0f;
        bitmapProperties.dpiY = 96.0f;
        bitmapProperties.bitmapOptions =
            D2D1_BITMAP_OPTIONS_TARGET |
            D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

        const HRESULT bitmapStatus = g_renderer.dx12.d2dContext->CreateBitmapFromDxgiSurface(
            surface,
            &bitmapProperties,
            &frame.bitmap);
        surface->Release();

        if (FAILED(bitmapStatus) || frame.bitmap == nullptr)
        {
            logger.Warn(
                "CreateBitmapFromDxgiSurface failed (HRESULT 0x%08lX)",
                static_cast<unsigned long>(bitmapStatus));
            SafeRelease(frame.wrappedTexture);
            backBuffer->Release();
            return false;
        }

        frame.resource = backBuffer;
        outBitmap = frame.bitmap;
        outWrappedTexture = frame.wrappedTexture;
        return true;
    }

    bool CreateDx12RenderTarget(ID3D12Device *device)
    {
        if (!EnsureFactories())
            return false;

        if (!EnsureDx12Backend(device))
            return false;

        g_renderer.swapChainIsDx12 = true;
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

        if (!EnsureFactories())
            return false;

        if (CreateDx11RenderTarget(swapChain))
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

        if (!g_renderer.unsupportedSwapChainLogged)
        {
            logger.Warn(
                "Swap chain is backed by neither Direct3D 11 nor Direct3D 12; overlay skipped");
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

    bool WaitForDx12Gpu()
    {
        Dx12Backend &backend = g_renderer.dx12;
        if (!backend.ownsQueue ||
            backend.queue == nullptr ||
            backend.fence == nullptr ||
            backend.fenceEvent == nullptr)
        {
            return true;
        }

        const UINT64 value = ++backend.fenceValue;
        if (FAILED(backend.queue->Signal(backend.fence, value)))
            return false;

        if (FAILED(backend.fence->SetEventOnCompletion(value, backend.fenceEvent)))
            return false;

        return WaitForSingleObject(backend.fenceEvent, 1000) == WAIT_OBJECT_0;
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
        const OverlayConfig &config)
    {
        if (g_renderer.dx12.d2dContext == nullptr ||
            g_renderer.dx12.device11on12 == nullptr ||
            g_renderer.dx12.context11 == nullptr)
        {
            return E_FAIL;
        }

        const UINT frameIndex = GetDx12BackBufferIndex(swapChain);

        ID2D1Bitmap1 *bitmap = nullptr;
        ID3D11Texture2D *wrappedTexture = nullptr;
        if (!EnsureDx12Frame(
                swapChain,
                frameIndex,
                bitmap,
                wrappedTexture))
        {
            return E_FAIL;
        }

        const D2D1_SIZE_F bitmapSize = bitmap->GetSize();
        if (!g_renderer.frameInfoLogged)
        {
            GetOverlayLogger().Info(
                "DX12 overlay frame index %u, bitmap %.0fx%.0f",
                static_cast<unsigned int>(frameIndex),
                bitmapSize.width,
                bitmapSize.height);
            g_renderer.frameInfoLogged = true;
        }
        if (bitmapSize.width <= config.x || bitmapSize.height <= config.y)
            return S_OK;

        const D2D1_RECT_F layoutRect = D2D1::RectF(
            config.x,
            config.y,
            bitmapSize.width,
            bitmapSize.height);

        ID3D11Resource *resources[1] = {
            static_cast<ID3D11Resource *>(wrappedTexture)};

        g_renderer.dx12.device11on12->AcquireWrappedResources(resources, 1);
        g_renderer.dx12.d2dContext->SetTarget(bitmap);

        const HRESULT drawStatus =
            DrawOverlayText(g_renderer.dx12.d2dContext, config, layoutRect);

        if (!g_renderer.drawResultLogged)
        {
            GetOverlayLogger().Info(
                "DX12 overlay first draw returned HRESULT 0x%08lX",
                static_cast<unsigned long>(drawStatus));
            g_renderer.drawResultLogged = true;
        }

        g_renderer.dx12.d2dContext->SetTarget(nullptr);
        g_renderer.dx12.device11on12->ReleaseWrappedResources(resources, 1);
        g_renderer.dx12.context11->Flush();

        if (!WaitForDx12Gpu())
        {
            static std::atomic<bool> waitErrorLogged{false};
            if (!waitErrorLogged.exchange(true))
            {
                GetOverlayLogger().Warn(
                    "Timed out waiting for Direct3D 12 overlay rendering");
            }
        }

        return drawStatus;
    }

    HRESULT RenderDx11Overlay(const OverlayConfig &config)
    {
        if (g_renderer.dx11Target == nullptr)
            return E_FAIL;

        const D2D1_SIZE_F renderSize = g_renderer.dx11Target->GetSize();
        if (renderSize.width <= config.x || renderSize.height <= config.y)
            return S_OK;

        const D2D1_RECT_F layoutRect = D2D1::RectF(
            config.x,
            config.y,
            renderSize.width,
            renderSize.height);

        return DrawOverlayText(g_renderer.dx11Target, config, layoutRect);
    }

    void RenderOverlay(IDXGISwapChain *swapChain)
    {
        if (swapChain == nullptr)
            return;

        OverlayConfig config;
        {
            std::lock_guard<std::mutex> lock(g_configMutex);
            config = g_config;
        }

        if (!config.visible || config.text.empty())
            return;

        if (!EnsureFactories())
            return;

        if (g_renderer.swapChain != swapChain ||
            (g_renderer.swapChainIsDx12
                 ? g_renderer.dx12.d2dContext == nullptr
                 : g_renderer.dx11Target == nullptr))
        {
            ReleaseRenderTargetResources();
            if (!CreateRenderTarget(swapChain))
                return;
        }

        EnsureTextFormat(config.fontSize);
        if (g_renderer.textFormat == nullptr)
            return;

        HRESULT drawStatus = S_OK;
        if (g_renderer.swapChainIsDx12)
        {
            drawStatus = RenderDx12Overlay(swapChain, config);
        }
        else
        {
            drawStatus = RenderDx11Overlay(config);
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

void TextOverlay::SetText(const char *text)
{
    try
    {
        std::wstring wideText = Utf8ToWide(text);
        std::lock_guard<std::mutex> lock(g_configMutex);
        g_config.text = std::move(wideText);
    }
    catch (...)
    {
    }
}

void TextOverlay::SetText(const std::string &text)
{
    SetText(text.c_str());
}

void TextOverlay::SetVisible(bool visible)
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.visible = visible;
}

bool TextOverlay::IsVisible()
{
    std::lock_guard<std::mutex> lock(g_configMutex);
    return g_config.visible;
}

void TextOverlay::SetPosition(float x, float y)
{
    if (!IsFiniteFloat(x) || !IsFiniteFloat(y))
        return;

    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.x = x;
    g_config.y = y;
}

void TextOverlay::SetFontSize(float fontSize)
{
    if (!IsFiniteFloat(fontSize) || fontSize < 1.0f)
        return;

    std::lock_guard<std::mutex> lock(g_configMutex);
    g_config.fontSize = fontSize;
}

void TextOverlay::SetColor(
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
HOOK_REGISTER(TextOverlay)
