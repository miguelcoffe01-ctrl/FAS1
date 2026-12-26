# Pesquisa e decisões tecnológicas — FAS1 0.1 Preview

## Captura

**Escolha atual: DXGI Desktop Duplication.** A API duplica o conteúdo composto do monitor e não depende da API gráfica usada pelo aplicativo visível. Isso torna possível trabalhar com conteúdo D3D, Vulkan ou OpenGL que esteja presente no desktop, sem injetar código no processo do jogo. A contrapartida é importante: o FAS1 precisa recortar a região da janela no monitor; janelas sobrepostas podem aparecer no recorte.

**Alternativa futura: Windows Graphics Capture.** O Win32 pode criar itens de captura diretamente de um `HWND` ou `HMONITOR` por meio das APIs de interoperabilidade. Capturar a janela individual reduziria o problema de oclusão; a implementação ainda precisa ser desenvolvida e testada com diferentes tipos de jogos.

## Processamento gráfico

**Escolha atual: Direct3D 11 + HLSL.** A primeira versão usa shaders de pixel e recursos convencionais de D3D11. O pipeline não depende de CUDA, e o hardware de referência AMD oferece suporte a DirectX 12, portanto também pode ser avaliado para módulos D3D12 futuros. O uso de D3D11 foi escolhido para manter o primeiro protótipo simples e amplo em compatibilidade.

O filtro atual não é FSR. QUALITY usa Lanczos-2 4×4; PERFORMANCE usa bilinear; ambos aplicam nitidez adaptativa controlada.

## AMD FSR 1

O FSR1 oficial é uma referência de integração futura, não uma dependência desta prévia. A AMD disponibiliza código-fonte sob MIT e oferece suporte a DirectX 11, DirectX 12 e Vulkan. Uma integração futura deverá preservar seus avisos/licença, usar a implementação oficial e ser comparada com o filtro atual em condições idênticas.

## IA neural

A IA está desativada e não há modelos ou pesos no pacote. DirectML é compatível com GPUs capazes de DirectX 12, incluindo gerações AMD GCN, e está disponível como componente do Windows 10 a partir da versão 1903. Entretanto, a Microsoft informa que DirectML está em modo de manutenção, sem novas funcionalidades planejadas. A escolha de runtime, modelo ONNX, pesos/licença, memória e latência deve ser feita depois de benchmark real no computador RX 560 4 GB; não basta o modelo abrir.

## Exclusão do overlay da captura

A janela de saída é layered, usa `WS_EX_TRANSPARENT` para passar eventos do mouse e solicita `WDA_EXCLUDEFROMCAPTURE` para não ser recapturada. O valor `WDA_EXCLUDEFROMCAPTURE` é suportado a partir do Windows 10 versão 2004 e depende de DWM estar compondo o desktop. A documentação alerta que display affinity não é garantia contra todo método de captura. O comportamento precisa ser validado no Windows-alvo antes de distribuir uma versão final.

## Fontes primárias

- Microsoft, Desktop Duplication API: https://learn.microsoft.com/windows-hardware/drivers/display/desktop-duplication-api
- Microsoft, Windows Graphics Capture interop: https://blogs.windows.com/windowsdeveloper/2019/09/16/new-ways-to-do-screen-capture/
- Microsoft, SetWindowDisplayAffinity: https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwindowdisplayaffinity
- Microsoft, Window Features / Layered Windows: https://learn.microsoft.com/windows/win32/winmsg/window-features
- Microsoft, DirectML: https://github.com/microsoft/DirectML
- AMD GPUOpen, FidelityFX Super Resolution 1: https://gpuopen.com/fidelityfx-superresolution/
- AMD, Radeon RX 560 specifications: https://www.amd.com/en/support/downloads/drivers.html/graphics/radeon-600-500-400/radeon-rx-500-series/radeon-rx-560.html
