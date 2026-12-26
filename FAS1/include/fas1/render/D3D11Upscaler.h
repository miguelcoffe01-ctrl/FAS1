#pragma once

#ifdef _WIN32
#include "fas1/core/Types.h"
#include "fas1/platform/ComPtr.h"

#include <d3d11.h>
#include <dxgi1_3.h>
#include <windows.h>
#include <string>

namespace fas1::render {

class D3D11Upscaler {
public:
    D3D11Upscaler() = default;
    ~D3D11Upscaler() = default;

    D3D11Upscaler(const D3D11Upscaler&) = delete;
    D3D11Upscaler& operator=(const D3D11Upscaler&) = delete;

    [[nodiscard]] bool initialize(ID3D11Device* device, HWND outputWindow,
                                  const std::wstring& shaderPath, std::wstring& error);
    [[nodiscard]] bool render(ID3D11ShaderResourceView* source,
                              SizeI desktopSize,
                              RectI crop,
                              const Settings& settings,
                              std::wstring& error);

private:
    struct alignas(16) ShaderConstants {
        float cropRect[4]{};
        float desktopSize[2]{};
        float sharpness{0.0F};
        std::uint32_t filterMode{0};
    };

    [[nodiscard]] bool createRenderTarget(std::wstring& error);

    platform::ComPtr<ID3D11Device> device_;
    platform::ComPtr<ID3D11DeviceContext> context_;
    platform::ComPtr<IDXGISwapChain1> swapChain_;
    platform::ComPtr<ID3D11RenderTargetView> renderTarget_;
    platform::ComPtr<ID3D11VertexShader> vertexShader_;
    platform::ComPtr<ID3D11PixelShader> pixelShader_;
    platform::ComPtr<ID3D11Buffer> constantsBuffer_;
    platform::ComPtr<ID3D11SamplerState> sampler_;
    platform::ComPtr<ID3D11RasterizerState> rasterizer_;
    SizeI outputSize_{};
};

} // namespace fas1::render
#endif
