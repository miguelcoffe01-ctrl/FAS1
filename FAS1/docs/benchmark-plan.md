# Plano de benchmark reproduzível (a executar em Windows)

Nenhum resultado de benchmark é publicado nesta prévia. Este documento define como coletar dados sem inventar ganhos.

## Fontes

Usar um conjunto fixo de screenshots/imagens capturadas em resolução original 640x480, 800x600, 960x540, 1024x576 e 1280x720, com conteúdo de jogo estático e sequências em movimento. Registrar SHA-256, dimensões, formato e origem de cada arquivo.

## Métodos de comparação

1. Bilinear de referência.
2. Lanczos-2 4x4 do FAS1.
3. Shader FAS1 QUALITY.
4. Shader FAS1 PERFORMANCE.
5. FSR1 oficial, apenas depois de integração correta e revisão da licença.

## Condições

- Mesma GPU/driver, resolução de saída e conjunto de entrada.
- V-Sync e limites de FPS documentados.
- Três execuções por caso, aquecimento prévio e logs brutos preservados.
- Separar latência CPU, duração GPU via timestamp queries, uso de VRAM e taxa de apresentação.

## Métricas

- PSNR e SSIM para comparações de imagem alinhadas.
- LPIPS somente se a dependência e seus pesos/licença forem validados.
- Média, mediana, P95 e P99 de latência.
- Artefatos em movimento avaliados em sequência, não somente em imagem estática.

Não comparar com Lossless Scaling sem versão identificada e condições equivalentes. Não extrapolar resultados de screenshot para desempenho em jogo real.
