#pragma once

#ifdef _WIN32
#include "fas1/core/Types.h"
#include "fas1/platform/ComPtr.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <string>

namespace fas1::capture {

enum class CaptureStatus {
    FrameReady,
    Timeout,
    Error
};

class DxgiDesktopCapture {
public:
    DxgiDesktopCapture() = default;
    ~DxgiDesktopCapture() = default;

    DxgiDesktopCapture(const DxgiDesktopCapture&) = delete;
    DxgiDesktopCapture& operator=(const DxgiDesktopCapture&) = delete;

    [[nodiscard]] bool initialize(HMONITOR monitor, std::wstring& error);
    [[nodiscard]] CaptureStatus acquireFrame(unsigned int timeoutMs, std::wstring& error);

    [[nodiscard]] ID3D11Device* device() const noexcept { return device_.get(); }
    [[nodiscard]] ID3D11DeviceContext* context() const noexcept { return context_.get(); }
    [[nodiscard]] ID3D11ShaderResourceView* frameShaderView() const noexcept { return frameView_.get(); }
    [[nodiscard]] SizeI desktopSize() const noexcept { return desktopSize_; }

private:
    [[nodiscard]] bool createDuplication(HMONITOR monitor, std::wstring& error);
    [[nodiscard]] bool ensureCopyResources(const D3D11_TEXTURE2D_DESC& sourceDesc, std::wstring& error);

    platform::ComPtr<IDXGIFactory1> factory_;
    platform::ComPtr<IDXGIAdapter1> adapter_;
    platform::ComPtr<IDXGIOutput1> output_;
    platform::ComPtr<IDXGIOutputDuplication> duplication_;
    platform::ComPtr<ID3D11Device> device_;
    platform::ComPtr<ID3D11DeviceContext> context_;
    platform::ComPtr<ID3D11Texture2D> copyTexture_;
    platform::ComPtr<ID3D11ShaderResourceView> frameView_;
    SizeI desktopSize_{};
    DXGI_FORMAT format_{DXGI_FORMAT_UNKNOWN};
};

} // namespace fas1::capture
#endif
