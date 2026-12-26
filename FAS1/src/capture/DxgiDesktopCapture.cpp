#include "fas1/capture/DxgiDesktopCapture.h"

#ifdef _WIN32
#include "fas1/platform/Win32Util.h"

#include <array>

namespace fas1::capture {
using fas1::platform::ComPtr;

bool DxgiDesktopCapture::initialize(const HMONITOR monitor, std::wstring& error) {
    if (!monitor) {
        error = L"Monitor inválido para captura.";
        return false;
    }
    return createDuplication(monitor, error);
}

bool DxgiDesktopCapture::createDuplication(const HMONITOR monitor, std::wstring& error) {
    HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory_.put()));
    if (FAILED(hr)) {
        error = L"Falha ao inicializar DXGI: " + platform::formatHResult(hr);
        return false;
    }

    bool foundOutput = false;
    for (UINT adapterIndex = 0; ; ++adapterIndex) {
        ComPtr<IDXGIAdapter1> candidateAdapter;
        hr = factory_->EnumAdapters1(adapterIndex, candidateAdapter.put());
        if (hr == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(hr)) continue;

        for (UINT outputIndex = 0; ; ++outputIndex) {
            ComPtr<IDXGIOutput> candidateOutput;
            hr = candidateAdapter->EnumOutputs(outputIndex, candidateOutput.put());
            if (hr == DXGI_ERROR_NOT_FOUND) break;
            if (FAILED(hr)) continue;

            DXGI_OUTPUT_DESC outputDesc{};
            if (FAILED(candidateOutput->GetDesc(&outputDesc))) continue;
            if (outputDesc.Monitor != monitor) continue;

            hr = candidateOutput->QueryInterface(__uuidof(IDXGIOutput1), reinterpret_cast<void**>(output_.put()));
            if (FAILED(hr)) {
                error = L"O monitor selecionado não oferece a interface DXGI Output 1.";
                return false;
            }
            adapter_ = std::move(candidateAdapter);
            foundOutput = true;
            break;
        }
        if (foundOutput) break;
    }

    if (!foundOutput || !adapter_ || !output_) {
        error = L"Não foi possível associar o jogo a um adaptador/monitor DXGI.";
        return false;
    }

    constexpr std::array<D3D_FEATURE_LEVEL, 2> featureLevels{
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0
    };
    D3D_FEATURE_LEVEL selectedLevel{};
    hr = D3D11CreateDevice(
        adapter_.get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        featureLevels.data(), static_cast<UINT>(featureLevels.size()), D3D11_SDK_VERSION,
        device_.put(), &selectedLevel, context_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar dispositivo Direct3D 11 na GPU selecionada: " + platform::formatHResult(hr);
        return false;
    }

    hr = output_->DuplicateOutput(device_.get(), duplication_.put());
    if (FAILED(hr)) {
        error = L"Não foi possível iniciar a captura DXGI deste monitor: " + platform::formatHResult(hr) +
                L". Feche overlays, desative HDR ou use o jogo em janela sem bordas.";
        return false;
    }

    DXGI_OUTDUPL_DESC duplicationDesc{};
    duplication_->GetDesc(&duplicationDesc);
    desktopSize_ = {static_cast<int>(duplicationDesc.ModeDesc.Width), static_cast<int>(duplicationDesc.ModeDesc.Height)};
    format_ = duplicationDesc.ModeDesc.Format;
    if (format_ != DXGI_FORMAT_B8G8R8A8_UNORM && format_ != DXGI_FORMAT_R8G8B8A8_UNORM) {
        error = L"Formato de monitor não suportado nesta versão (use SDR com BGRA/RGBA de 8 bits).";
        return false;
    }
    return true;
}

bool DxgiDesktopCapture::ensureCopyResources(const D3D11_TEXTURE2D_DESC& sourceDesc, std::wstring& error) {
    D3D11_TEXTURE2D_DESC current{};
    if (copyTexture_) {
        copyTexture_->GetDesc(&current);
        if (current.Width == sourceDesc.Width && current.Height == sourceDesc.Height && current.Format == sourceDesc.Format) {
            return true;
        }
        frameView_.reset();
        copyTexture_.reset();
    }

    D3D11_TEXTURE2D_DESC copyDesc{};
    copyDesc.Width = sourceDesc.Width;
    copyDesc.Height = sourceDesc.Height;
    copyDesc.MipLevels = 1;
    copyDesc.ArraySize = 1;
    copyDesc.Format = sourceDesc.Format;
    copyDesc.SampleDesc.Count = 1;
    copyDesc.SampleDesc.Quality = 0;
    copyDesc.Usage = D3D11_USAGE_DEFAULT;
    copyDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    copyDesc.CPUAccessFlags = 0;
    copyDesc.MiscFlags = 0;

    HRESULT hr = device_->CreateTexture2D(&copyDesc, nullptr, copyTexture_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar textura de cópia para o frame: " + platform::formatHResult(hr);
        return false;
    }
    hr = device_->CreateShaderResourceView(copyTexture_.get(), nullptr, frameView_.put());
    if (FAILED(hr)) {
        error = L"Falha ao criar Shader Resource View: " + platform::formatHResult(hr);
        return false;
    }
    desktopSize_ = {static_cast<int>(sourceDesc.Width), static_cast<int>(sourceDesc.Height)};
    format_ = sourceDesc.Format;
    return true;
}

CaptureStatus DxgiDesktopCapture::acquireFrame(const unsigned int timeoutMs, std::wstring& error) {
    if (!duplication_ || !device_ || !context_) {
        error = L"A captura DXGI não foi inicializada.";
        return CaptureStatus::Error;
    }

    DXGI_OUTDUPL_FRAME_INFO frameInfo{};
    ComPtr<IDXGIResource> resource;
    const HRESULT acquireResult = duplication_->AcquireNextFrame(timeoutMs, &frameInfo, resource.put());
    if (acquireResult == DXGI_ERROR_WAIT_TIMEOUT) {
        return CaptureStatus::Timeout;
    }
    if (acquireResult == DXGI_ERROR_ACCESS_LOST) {
        error = L"O acesso ao monitor foi perdido (DXGI_ERROR_ACCESS_LOST). Desative e reative o FAS1.";
        return CaptureStatus::Error;
    }
    if (FAILED(acquireResult)) {
        error = L"Falha ao capturar frame: " + platform::formatHResult(acquireResult);
        return CaptureStatus::Error;
    }

    const auto releaseFrame = [this]() { duplication_->ReleaseFrame(); };
    ComPtr<ID3D11Texture2D> sourceTexture;
    HRESULT hr = resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(sourceTexture.put()));
    if (FAILED(hr)) {
        releaseFrame();
        error = L"A imagem capturada não pôde ser convertida em textura D3D11.";
        return CaptureStatus::Error;
    }

    D3D11_TEXTURE2D_DESC sourceDesc{};
    sourceTexture->GetDesc(&sourceDesc);
    if (sourceDesc.SampleDesc.Count != 1 ||
        (sourceDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && sourceDesc.Format != DXGI_FORMAT_R8G8B8A8_UNORM)) {
        releaseFrame();
        error = L"O frame recebido usa um formato que esta versão ainda não processa.";
        return CaptureStatus::Error;
    }

    if (!ensureCopyResources(sourceDesc, error)) {
        releaseFrame();
        return CaptureStatus::Error;
    }

    context_->CopyResource(copyTexture_.get(), sourceTexture.get());
    releaseFrame();
    return CaptureStatus::FrameReady;
}

} // namespace fas1::capture
#endif
