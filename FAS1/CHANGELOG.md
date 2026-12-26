# Changelog

## 0.1.0 Preview — primeira base espacial

- Criada a estrutura modular em C++20/CMake.
- Criada a interface Win32 com seleção de janela e perfis QUALITY/PERFORMANCE.
- Adicionada captura externa de monitor via DXGI Desktop Duplication.
- Adicionado recorte da janela escolhida e apresentação com preservação de proporção.
- Adicionado shader HLSL com Lanczos-2 para QUALITY e bilinear para PERFORMANCE.
- Adicionada nitidez adaptativa controlável.
- Adicionados logs e métricas observáveis, com N/D para métricas que não podem ser medidas.
- Adicionados testes portáveis do núcleo matemático.
- Reconstrução temporal e IA neural explicitamente adiadas; não são apresentadas como implementadas.
