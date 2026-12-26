# Arquitetura técnica — FAS1 0.1 Preview

## Pipeline implementado

```text
Enumeração de HWNDs
       |
       v
Monitor associado à janela
       |
       v
DXGI Desktop Duplication
       |
       v
Cópia GPU para textura com SRV
       |
       v
Recorte do retângulo visível da janela
       |
       v
Pixel shader D3D11
  QUALITY: Lanczos-2 4x4
  PERFORMANCE: bilinear
  + nitidez adaptativa
       |
       v
Viewport com proporção preservada
       |
       v
Swap chain em janela topmost sem bordas
```

## Decisões

- **DXGI Desktop Duplication:** permite obter o desktop composto independentemente da API gráfica utilizada pelo aplicativo visível no monitor. O FAS1 captura o monitor e recorta a região associada ao HWND escolhido. Isso evita injeção no processo, mas implica que janelas sobrepostas podem contaminar a imagem capturada.
- **Direct3D 11:** pipeline de shader tradicional, com suporte amplo em hardware AMD; evita dependência de CUDA.
- **Blt-model swap chain:** a janela de saída precisa ser layered e mouse-through. A prévia usa `DXGI_SWAP_EFFECT_DISCARD` para manter compatibilidade com `WS_EX_LAYERED` + `SetLayeredWindowAttributes`, aceitando uma troca de eficiência em relação ao flip model.
- **Sem IA na primeira versão:** não foi selecionado um modelo sem benchmark real de latência/memória na RX 560 4 GB.
- **Sem acumulação temporal:** sem fluxo óptico e reprojeção confiáveis, acumular frames poderia causar ghosting. O MVP mantém processamento espacial por frame.

## Limitações observáveis

- A medição de tempo é o tempo de CPU no trecho de processamento e submissão antes/depois de `Present`; não é timestamp de conclusão da GPU.
- FPS de captura é taxa de atualizações obtidas do desktop duplicado, não FPS interno do jogo.
- FPS de apresentação conta chamadas `Present` que retornam sem erro; não é medição de scanout físico do monitor.
- CPU é estimada por `GetProcessTimes`; uso de GPU e VRAM são N/D.
- O backend atual não detecta optical flow, HUD ou desoclusão.
- O painel FAS1 é minimizado durante a exibição do overlay; Ctrl + Alt + F10 solicita parada global e restaura a interface.

## Segurança e compatibilidade

- Não injeta DLL, não lê memória do jogo e não altera o processo selecionado.
- Não há contorno de anti-cheat.
- A saída usa `WDA_EXCLUDEFROMCAPTURE`; a aplicação falha de forma fechada se o Windows rejeitar essa configuração, mas a ausência de recaptura exige validação manual na plataforma de destino.
- Conteúdo protegido pode aparecer preto ou indisponível.
- A implementação é SDR BGRA/RGBA de 8 bits e uma saída por monitor.
