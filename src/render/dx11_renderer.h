#pragma once
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace Render {
    class IMediaPlayer;

    class DX11Renderer {
    public:
        DX11Renderer();
        ~DX11Renderer();

        bool Initialize(HWND hwnd);
        void Cleanup();

        // Advances and draws the active media only if it has a new frame to show.
        // Returns true when it drew something (caller should Present), false when there
        // was nothing new (caller should skip Present and idle briefly). This decouples
        // present rate from the monitor refresh so a 30fps video doesn't redraw/present
        // 144 times/sec on a high-refresh monitor.
        bool RenderFrame();
        // Presents the current frame. syncInterval is the number of vblanks to wait
        // (1 = every refresh = smoothest at monitor Hz; 2 = half rate; etc.). Pacing is
        // done by the hardware here, which is judder-free unlike a Sleep-based limiter.
        HRESULT Present(UINT syncInterval = 1);
        // Non-rendering present used to poll whether the window is still occluded.
        HRESULT TestOcclusion();
        // Asks for new swap chain buffers (e.g. after a resolution / display change). Safe to
        // call from any thread: the render thread applies it at its next RenderFrame, so the
        // swap chain and render target are only ever touched by one thread.
        void RequestResize(UINT width, UINT height);
        bool HasPendingResize() const { return m_pendingSize.load() != 0; }

        ID3D11Device* GetDevice() const { return m_device.Get(); }
        ID3D11DeviceContext* GetContext() const { return m_context.Get(); }

        // Swaps in a new media player. The previous player is stopped, cleaned up and
        // destroyed under the render lock so the render thread never touches a freed player.
        void SetMediaPlayer(std::unique_ptr<IMediaPlayer> player);
        IMediaPlayer* GetMediaPlayer() const { return m_mediaPlayer.get(); }

    private:
        HWND m_hwnd;
        ComPtr<ID3D11Device> m_device;
        ComPtr<ID3D11DeviceContext> m_context;
        ComPtr<IDXGISwapChain> m_swapChain;
        ComPtr<ID3D11RenderTargetView> m_renderTargetView;

        bool CreateDeviceAndSwapChain();
        bool CreateRenderTarget();
        bool Resize(UINT width, UINT height);
        // Recomputes one D3D viewport per monitor (relative to the virtual-desktop origin)
        // so the same wallpaper is drawn full-size on every screen instead of stretched.
        void UpdateMonitorLayout();

        std::unique_ptr<IMediaPlayer> m_mediaPlayer;
        std::mutex m_mediaMutex; // guards m_mediaPlayer against concurrent swap/render

        std::atomic<UINT64> m_pendingSize{ 0 }; // width << 32 | height; 0 = nothing pending
        // Forces the current frame to be drawn again even though the media has no new one.
        bool m_redraw = false;
        bool m_hasFrame = false;  // the active player has produced a frame (guarded by m_mediaMutex)
        int m_drawnFitMode = -1;  // fit mode the last frame was drawn with

        std::vector<D3D11_VIEWPORT> m_viewports; // one per monitor
        int m_virtualLeft = 0;
        int m_virtualTop = 0;

        // VS constant buffer (register b1) carrying the per-monitor aspect-fit scale so a
        // video/gif keeps its aspect ratio instead of stretching to each monitor.
        ComPtr<ID3D11Buffer> m_scaleCB;
        // Scissor-enabled rasterizer state so Fill/Center scaling (quad drawn past the
        // NDC edges) is clipped to each monitor instead of spilling into neighbours.
        ComPtr<ID3D11RasterizerState> m_scissorRaster;
        bool CreateScaleBuffer();
        // Computes the NDC xy scale for the active fit mode given content vs viewport size.
        void SetFitScale(const D3D11_VIEWPORT& vp, UINT contentW, UINT contentH);
    };
}
