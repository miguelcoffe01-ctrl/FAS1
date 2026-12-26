# Estado de build e testes desta entrega

Data da preparação: 25/12/2026.

## Testado neste ambiente

Ambiente: Linux x86_64, CMake 3.31.6, Ninja, GCC 14.2 e Clang 17.

| Verificação | Resultado |
|---|---|
| Configuração CMake + Ninja (GCC) | PASSOU |
| Compilação do núcleo portátil (GCC) | PASSOU |
| Testes automatizados (GCC) | 1/1 teste CTest passou; 9 verificações internas passaram |
| Configuração CMake + Ninja (Clang) | PASSOU |
| Compilação do núcleo portátil (Clang) | PASSOU |
| Testes automatizados (Clang) | 1/1 teste CTest passou; 9 verificações internas passaram |
| Compilação da aplicação Win32/DXGI/D3D11 | NÃO EXECUTADA |
| Execução em Windows 10 + RX 560 | NÃO EXECUTADA |
| Benchmark de qualidade/FPS | NÃO EXECUTADO |

## Motivo de não haver executável

O ambiente de desenvolvimento desta sessão é Linux e não possui Windows SDK, Visual Studio/MSVC, MinGW-w64 ou Wine. Portanto, não é possível afirmar que o alvo Win32 compila ou executa corretamente aqui. O arquivo `scripts/build_windows.ps1` prepara a compilação x64 no Windows com Visual Studio 2022 e roda os testes nesse ambiente.

Nenhum `FAS1.exe` foi criado ou incluído. O ZIP entregue é o código-fonte completo desta prévia, não um pacote binário pronto para jogar.

## Itens obrigatórios antes de chamar a versão 1.0 de concluída

1. Executar o build Windows e corrigir erros do compilador/SDK.
2. Testar captura de janela visível, janela minimizada, janelas sobrepostas, HDR desligado/ligado e mudança de monitor.
3. Confirmar mouse-through, foco do jogo e hotkey Ctrl+Alt+F10.
4. Confirmar que a janela de saída não reaparece dentro do próprio frame capturado.
5. Testar RX 560 4 GB com jogos e resoluções 480p/540p/720p; medir latência real de GPU.
6. Integrar testes de sequências de frames e benchmarks reproduzíveis.
7. Só então avançar com temporal reconstruction e inferência neural opcional.

## Preparação adicional para instalador

Foi adicionado `installer/FAS1.iss` (Inno Setup 6) e o script `scripts/build_windows.ps1` agora gera ZIP portátil e, quando Inno Setup 6 está instalado, um instalador x64 `FAS1-Setup-0.1.0-preview-x64.exe`. O instalador ainda não foi compilado nem testado neste ambiente Linux. A versão continua sendo prévia 0.1.0; os recursos temporal e neural não foram implementados.

## Compilação automática na nuvem

O projeto inclui `.github/workflows/windows-build.yml`. Ao enviar o código para um repositório GitHub nas branches `main` ou `master`, abrir um pull request para essas branches ou executar manualmente a ação **FAS1 Windows build**, o GitHub Actions usa um runner Windows 2022, instala Inno Setup 6, compila com Visual Studio 2022/CMake, executa os testes e publica os arquivos gerados como artefato da execução.

O artefato esperado contém o instalador `FAS1-Setup-*-x64.exe` e o pacote portátil `FAS1-preview-portable-win-x64.zip`. Os artefatos ficam disponíveis por 30 dias. Se a compilação falhar, a execução tenta publicar diagnósticos por 7 dias.

Esta automação apenas compila e empacota o estado atual do código. Ela não transforma o MVP 0.1.0-preview em uma versão final nem substitui testes reais de captura, apresentação e qualidade em um PC Windows com GPU AMD.
