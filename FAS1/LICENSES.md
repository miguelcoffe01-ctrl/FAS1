# Licenças e dependências

## Código FAS1 desta prévia

Os arquivos originais deste projeto são licenciados sob MIT; consulte o arquivo `LICENSE`. Nenhuma biblioteca de terceiros foi copiada para o repositório nesta entrega.

## APIs do sistema

A aplicação utiliza APIs e bibliotecas fornecidas pelo Windows SDK:

- Direct3D 11 (`d3d11`)
- DXGI / Desktop Duplication (`dxgi`)
- D3DCompiler (`d3dcompiler`)
- DWM (`dwmapi`)
- Common Controls (`comctl32`)
- Process Status API (`psapi`)

Esses componentes são dependências do sistema/SDK, não código de terceiros incorporado ao repositório. A compilação MSVC é configurada para usar o runtime C/C++ estático (`/MT`) na aplicação.

## AMD FidelityFX Super Resolution 1

O código oficial do FSR1 **não está incluído nem integrado** nesta prévia. O projeto atual usa um shader próprio Lanczos-2/bilinear. Caso FSR1 seja integrado em uma versão futura, deverá ser incluído seu aviso de copyright e a licença MIT conforme o repositório oficial AMD GPUOpen.

## Modelos de IA

Nenhum modelo ONNX ou peso neural está incluído. A versão atual não realiza inferência de IA e não envia imagens ou dados para servidores externos.
