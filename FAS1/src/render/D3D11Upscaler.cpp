#include "fas1/render/D3D11Upscaler.h"

#ifdef _WIN32
#include "fas1/core/ScalingMath.h"
#include "fas1/platform/Win32Util.h"

#include <d3dcompiler.h>


namespace fas1::render {
using fas1::platform::ComPtr;

bool D3D11Upscaler::initialize(ID3D11Device* device, const HWND outputWindow,
                               const std::wstring& shaderPath, std::wstring& error) {
    if (!device || !outputWindow) {
        error = L"Dispositivo D3D11 ou janela de saída inválidos.";
        return false;
    }
    device_ = ComPtr<ID3D11Device>(device);
    device_->AddRef();
    device_->GetImmediateContext(context_.put());
    if (!context_) {
        error = L"Não foi possível obter o contexto imediato do Direct3D 11.";
        return false;
    }

    ComPtr<IDXGIDevice> dxgiDevice;
    HRESULT hr = device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(dxgiDevice.put()));
    if (FAILED(hr)) {
        error = L"Falha ao obter a interface DXGI do dispositivo: " + platform::formatHResult(hr);
        return false;
    }
    ComPtr<IDXGIAdapter> adapter;
    hr = dxgiDevice->GetAdapter(adapter.put());
    if (FAILED(hr)) {
        error = L"Falha ao obter o adaptador DXGI: " + platform::formatHResult(hr);
        return false;
    }
    ComPtr<IDXGIFactory2> factory;
    hr = adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(factory.put()));
    if (FAILED(hr)) {
        error = L"O sistema não oferece a interface DXGI Factory 2 necessária: " + platform::formatHResult(hr);
        return false;
    }

    RECT outputRect{};
    GetWindowRect(outputWindow, &outputRect);
    outputSize_ = {outputRect.right - outputRect.left, outputRect.bottom - outputRect.top};

    DXGI_SWAP_CHAIN_DESC1 swapDesc{};
    swapDesc.Width = static_cast<UINT>(outputSize_.width);
    swapDesc.Height = static_cast<UINT>(outputSize_.height);
    swapDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    swapDesc.Stereo = FALSE;
    swapDesc.SampleDesc.Count = 1;
    swapDesc.SampleDesc.Quality = 0;
    swapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    // The classic blt-model swap chain is deliberately used here because the overlay
    // is a WS_EX_LAYERED + WS_EX_TRANSPARENT window for mouse passthrough. The flip model
    // is more efficient but does not work reliably with SetLayeredWindowAttributes.
    swapDesc.BufferCount = 1;
    swapDesc.Scaling = DXGI_SCALING_STRETCH;
    swapDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    swapDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    swapDesc.Flags = 0;

    hr = factory->CreateSwapChainForHwnd(device_.get(), outputWindow, &swapDesc, nullptr, nullptr, swapChain_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar a superfície de apresentação do FAS1: " + platform::formatHResult(hr);
        return false;
    }
    factory->MakeWindowAssociation(outputWindow, DXGI_MWA_NO_ALT_ENTER);

    ComPtr<IDXGISwapChain2> swapChain2;
    if (SUCCEEDED(swapChain_->QueryInterface(__uuidof(IDXGISwapChain2), reinterpret_cast<void**>(swapChain2.put())))) {
        swapChain2->SetMaximumFrameLatency(1);
    }

    if (!createRenderTarget(error)) {
        return false;
    }

    const UINT compileFlags = D3DCOMPILE_ENABLE_STRICTNESS;
    ComPtr<ID3DBlob> vertexCode;
    ComPtr<ID3DBlob> pixelCode;
    ComPtr<ID3DBlob> errorBlob;
    hr = D3DCompileFromFile(shaderPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
                            "VSMain", "vs_5_0", compileFlags, 0,
                            vertexCode.put(), errorBlob.put());
    if (FAILED(hr)) {
        error = L"Falha ao compilar o vertex shader: " + platform::formatHResult(hr);
        if (errorBlob) {
            const char* compilerText = static_cast<const char*>(errorBlob->GetBufferPointer());
            const int chars = MultiByteToWideChar(CP_UTF8, 0, compilerText, static_cast<int>(errorBlob->GetBufferSize()), nullptr, 0);
            if (chars > 0) {
                std::wstring wide(static_cast<std::size_t>(chars), L'\0');
                MultiByteToWideChar(CP_UTF8, 0, compilerText, static_cast<int>(errorBlob->GetBufferSize()), wide.data(), chars);
                error += L"\n" + wide;
            }
        }
        return false;
    }
    errorBlob.reset();
    hr = D3DCompileFromFile(shaderPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
                            "PSMain", "ps_5_0", compileFlags, 0,
                            pixelCode.put(), errorBlob.put());
    if (FAILED(hr)) {
        error = L"Falha ao compilar o pixel shader: " + platform::formatHResult(hr);
        return false;
    }

    hr = device_->CreateVertexShader(vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(), nullptr, vertexShader_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar vertex shader: " + platform::formatHResult(hr);
        return false;
    }
    hr = device_->CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(), nullptr, pixelShader_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar pixel shader: " + platform::formatHResult(hr);
        return false;
    }

    D3D11_BUFFER_DESC bufferDesc{};
    bufferDesc.ByteWidth = sizeof(ShaderConstants);
    bufferDesc.Usage = D3D11_USAGE_DEFAULT;
    bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    hr = device_->CreateBuffer(&bufferDesc, nullptr, constantsBuffer_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar buffer de constantes: " + platform::formatHResult(hr);
        return false;
    }

    D3D11_SAMPLER_DESC samplerDesc{};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.MinLOD = 0.0F;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
    hr = device_->CreateSamplerState(&samplerDesc, sampler_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar sampler de textura: " + platform::formatHResult(hr);
        return false;
    }

    D3D11_RASTERIZER_DESC rasterDesc{};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthClipEnable = TRUE;
    hr = device_->CreateRasterizerState(&rasterDesc, rasterizer_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar estado de rasterização: " + platform::formatHResult(hr);
        return false;
    }

    return true;
}

bool D3D11Upscaler::createRenderTarget(std::wstring& error) {
    ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT hr = swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.put()));
    if (FAILED(hr)) {
        error = L"Não foi possível obter o buffer de apresentação: " + platform::formatHResult(hr);
        return false;
    }
    hr = device_->CreateRenderTargetView(backBuffer.get(), nullptr, renderTarget_.put());
    if (FAILED(hr)) {
        error = L"Não foi possível criar o render target: " + platform::formatHResult(hr);
        return false;
    }
    return true;
}

bool D3D11Upscaler::render(ID3D11ShaderResourceView* source,
                           const SizeI desktopSize,
                           const RectI crop,
                           const Settings& rawSettings,
                           std::wstring& error) {
    if (!source || !swapChain_ || !renderTarget_ || !crop.valid() || desktopSize.width <= 0 || desktopSize.height <= 0) {
        error = L"Parâmetros inválidos ao processar o frame.";
        return false;
    }

    const Settings settings = sanitizeSettings(rawSettings);
    const Viewport fitted = computeFitViewport({crop.width(), crop.height()}, outputSize_);
    if (fitted.width <= 0 || fitted.height <= 0) {
        error = L"Não foi possível calcular a área de saída.";
        return false;
    }

    const float clearColor[4]{0.0F, 0.0F, 0.0F, 1.0F};
    ID3D11RenderTargetView* renderTarget = renderTarget_.get();
    context_->OMSetRenderTargets(1, &renderTarget, nullptr);
    context_->ClearRenderTargetView(renderTarget_.get(), clearColor);

    D3D11_VIEWPORT viewport{};
    viewport.TopLeftX = static_cast<float>(fitted.x);
    viewport.TopLeftY = static_cast<float>(fitted.y);
    viewport.Width = static_cast<float>(fitted.width);
    viewport.Height = static_cast<float>(fitted.height);
    viewport.MinDepth = 0.0F;
    viewport.MaxDepth = 1.0F;
    context_->RSSetViewports(1, &viewport);
    context_->RSSetState(rasterizer_.get());

    ShaderConstants constants{};
    constants.cropRect[0] = static_cast<float>(crop.left);
    constants.cropRect[1] = static_cast<float>(crop.top);
    constants.cropRect[2] = static_cast<float>(crop.width());
    constants.cropRect[3] = static_cast<float>(crop.height());
    constants.desktopSize[0] = static_cast<float>(desktopSize.width);
    constants.desktopSize[1] = static_cast<float>(desktopSize.height);
    constants.sharpness = settings.sharpness;
    constants.filterMode = settings.profile == Profile::Quality ? 1U : 0U;
    context_->UpdateSubresource(constantsBuffer_.get(), 0, nullptr, &constants, 0, 0);

    context_->IASetInputLayout(nullptr);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vertexShader_.get(), nullptr, 0);
    context_->PSSetShader(pixelShader_.get(), nullptr, 0);
    ID3D11Buffer* constantsBuffer = constantsBuffer_.get();
    ID3D11SamplerState* sampler = sampler_.get();
    context_->PSSetConstantBuffers(0, 1, &constantsBuffer);
    context_->PSSetSamplers(0, 1, &sampler);
    context_->PSSetShaderResources(0, 1, &source);
    context_->Draw(3, 0);

    ID3D11ShaderResourceView* nullView = nullptr;
    context_->PSSetShaderResources(0, 1, &nullView);
    const HRESULT presentResult = swapChain_->Present(0, 0);
    if (FAILED(presentResult) && presentResult != DXGI_ERROR_WAS_STILL_DRAWING) {
        error = L"Falha ao apresentar o frame reconstruído: " + platform::formatHResult(presentResult);
        return false;
    }
    return true;
}

} // namespace fas1::render
#endif
