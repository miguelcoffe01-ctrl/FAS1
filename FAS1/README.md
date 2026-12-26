# FAS1 — Full AI Scaling 1

**Versão do código: 0.1.0 Preview (MVP espacial)**  
**Plataforma-alvo: Windows 10 64 bits, versão 2004 ou posterior**  
**API gráfica: DXGI Desktop Duplication + Direct3D 11 + HLSL**

O FAS1 é um projeto de upscaling externo para jogos. Esta entrega implementa a primeira base funcional do pipeline: enumeração de janelas, captura de monitor via DXGI, recorte da janela selecionada, reconstrução espacial na GPU, apresentação em uma janela de saída e interface com os perfis QUALITY e PERFORMANCE.

> **Transparência:** esta é uma prévia técnica, não a versão comercial completa descrita no documento de requisitos. O código Windows não pôde ser compilado nem executado neste ambiente Linux, pois não há Windows SDK, Visual Studio ou compilador cruzado instalado. Os testes executados aqui cobrem apenas o núcleo matemático portátil. Não há `FAS1.exe` validado nesta entrega.

## O que está implementado no código

- Interface Win32 com lista de janelas, atualização da lista, dois perfis e controle de nitidez.
- Captura do monitor associado à janela selecionada usando DXGI Desktop Duplication.
- Recorte da área visível da janela escolhida, com detecção do retângulo a cada frame.
- Processamento em GPU com Direct3D 11.
- Perfil **QUALITY**: filtro de reconstrução Lanczos-2 4×4, com nitidez adaptativa moderada.
- Perfil **PERFORMANCE**: amostragem bilinear por hardware, com nitidez adaptativa mais leve.
- Preservação de proporção, com letterboxing quando necessário.
- Saída em janela sem bordas no tamanho nativo do monitor selecionado, com pass-through de mouse.
- Exclusão da janela de saída da captura por `WDA_EXCLUDEFROMCAPTURE`, com falha segura caso a chamada não seja aceita pelo Windows.
- Medição de FPS de captura, processamento e apresentação; tempo médio e P95 do trecho de processamento/submissão; CPU do processo estimada e working set do processo.
- Log local em `%LOCALAPPDATA%\FAS1\logs\fas1.log`.
- Testes automatizados para funções matemáticas independentes do Windows.

## O que ainda não está implementado

- Optical flow, motion vectors, reprojeção e reconstrução temporal com compensação de movimento.
- Redução temporal de cintilação, detecção de desoclusão e histórico de quadros.
- Inferência neural, ONNX Runtime, DirectML ou pesos de modelos.
- Integração do código oficial AMD FSR1/EASU/RCAS. O shader atual é uma implementação própria baseada em Lanczos-2 e filtragem bilinear; não deve ser confundido com FSR.
- Medição confiável de FPS interno do jogo, uso de GPU, VRAM ou quadros realmente descartados. A captura é externa, por isso o FPS original aparece como N/D.
- Configurações persistentes, atalho global configurável, detecção automática de perfil, benchmark de qualidade (SSIM/PSNR/LPIPS) e instalador. O atalho fixo de parada desta prévia é Ctrl + Alt + F10.
- Captura isolada de janelas cobertas por outros aplicativos: o backend atual duplica o monitor e recorta a área da janela. Mantenha o jogo em primeiro plano e sem janelas sobrepostas.
- Composição do cursor de hardware: esta prévia não processa metadados de forma/posição de cursor do DXGI; o cursor pode não aparecer na imagem de saída em alguns drivers/modos.

Nenhuma dessas funções ausentes é simulada na interface.

## Requisitos de compilação

- Windows 10 x64, versão 2004 (build 19041) ou posterior.
- Visual Studio 2022 com workload **Desktop development with C++**.
- Windows 10/11 SDK instalado pelo Visual Studio.
- CMake 3.24 ou superior.
- GPU com Direct3D 11 e driver funcional. A implementação não depende de CUDA nem de hardware NVIDIA.

## Compilar no Windows

Abra um terminal PowerShell no diretório do projeto e execute:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\build_windows.ps1
```

O script configura CMake x64, compila, executa os testes e monta:

```text
dist/
  FAS1-portable/
    FAS1.exe
    README.md
    LICENSES.md
    LICENSE
    fas1.defaults.ini
    assets/
      shaders/
        upscale.hlsl
  FAS1-0.1-preview-portable-win-x64.zip
```

Também é possível abrir o projeto no Visual Studio como projeto CMake ou executar diretamente:

```powershell
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64
cmake --build build-windows --config Release
ctest --test-dir build-windows -C Release --output-on-failure
```

## Usar a prévia

1. Extraia o pacote portátil no Windows.
2. Execute `FAS1.exe`.
3. Abra o jogo em modo janela sem bordas ou janela comum, preferencialmente sem outras janelas cobrindo o jogo.
4. Atualize a lista e selecione a janela do jogo.
5. Escolha QUALITY ou PERFORMANCE.
6. Ajuste a nitidez, se necessário.
7. Ative o scaling. A janela de saída cobre o monitor selecionado.
8. Durante o overlay, a janela de controle é minimizada. Pressione **Ctrl + Alt + F10** para parar e restaurar o FAS1.

### Limitações importantes de captura

O backend DXGI Desktop Duplication captura o conteúdo composto do monitor. Ele não injeta DLL, não lê a memória do jogo e não modifica o processo do jogo. A compatibilidade com jogos específicos, overlays e anti-cheats não pode ser garantida. Não há tentativa de contornar anti-cheat ou conteúdo protegido.

A janela de saída é layered e transparente a eventos de mouse; por isso esta prévia usa o swap chain legado D3D11 (`DXGI_SWAP_EFFECT_DISCARD`) em vez do flip model, que é mais eficiente mas não combina de forma confiável com `SetLayeredWindowAttributes`. A exclusão da janela de saída usa `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)`. Essa opção foi introduzida no Windows 10 versão 2004 e depende da composição do Desktop Window Manager. O próprio contrato da API não oferece garantia de proteção contra todos os mecanismos de captura; por isso, a exclusão da janela precisa ser validada no computador-alvo. O FAS1 aborta se o Windows rejeitar a configuração, mas isso não substitui o teste visual de ausência de recaptura.

A versão atual aceita somente superfícies SDR BGRA/RGBA de 8 bits. HDR, sessões remotas, monitores com configurações incomuns, janelas minimizadas e jogos em fullscreen exclusivo podem não funcionar. O procedimento preferido é usar janela sem bordas.

## Arquitetura

```text
src/
  app/          Interface Win32 e ciclo de vida da engine
  capture/      Captura DXGI Desktop Duplication
  core/         Tipos, proporção, recorte e métricas matemáticas
  platform/    Enumeração de janelas, monitor e janela de saída
  render/       Pipeline D3D11 e apresentação
assets/
  shaders/      Shader HLSL espacial
config/         Valores padrão documentados
scripts/        Build Windows e testes portáveis
tests/          Testes automatizados do núcleo
```

## Testes disponíveis nesta entrega

Os testes portáveis verificam:

- dimensionamento 16:9;
- preservação de proporção de fonte 4:3 em monitor 16:9;
- rejeição de dimensões inválidas;
- clipping de retângulos de captura;
- cálculo de percentil 95;
- sanitização de valores e perfil.

No ambiente Linux de desenvolvimento, foram executados com CMake + Ninja + GCC. Os testes da captura DXGI e do renderizador D3D11 precisam ser executados em Windows com hardware real.

## Próximos marcos técnicos

1. Compilar e validar captura/apresentação no Windows 10 e corrigir diferenças de driver.
2. Adicionar testes de janela minimizada, mudança de resolução, perda de captura e múltiplos monitores.
3. Medir tempo GPU com timestamp queries e validar a exclusão da janela de saída na captura DXGI.
4. Integrar e comparar o shader oficial AMD FSR1, respeitando a licença MIT, em vez de atribuir seu nome ao filtro atual.
5. Projetar um módulo temporal experimental com rejeição de histórico e estimativa de movimento externa.
6. Avaliar modelos ONNX pequenos apenas depois de medir latência e memória no hardware-alvo.

O alvo de hardware declarado no projeto é uma Radeon RX 560 4 GB. A implementação usa Direct3D 11 e não requer CUDA. O desempenho final ainda precisa ser medido nessa placa; nenhum FPS ou ganho de qualidade é prometido nesta prévia.
