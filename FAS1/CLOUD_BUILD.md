# Como gerar o instalador FAS1 na nuvem

## O que você precisa

- Uma conta GitHub.
- O arquivo ZIP do projeto FAS1.
- Um repositório GitHub para armazenar o código.

Não é necessário instalar Codex, Claude, Visual Studio, CMake ou Inno Setup no seu computador. A compilação acontece em um computador Windows temporário do GitHub Actions.

## Configuração inicial

1. Crie um repositório no GitHub chamado `FAS1` (pode ser privado).
2. Envie todo o conteúdo desta pasta para a raiz do repositório. Preserve a pasta `.github/workflows` — ela contém a automação.
3. Abra a aba **Actions** do repositório.
4. Selecione **FAS1 Windows build** e clique em **Run workflow**. Também será executado automaticamente quando houver push em `main`/`master` ou pull request direcionado a essas branches.
5. Aguarde a execução terminar. Abra a execução concluída e localize a seção **Artifacts**.
6. Baixe `FAS1-Windows-x64-...`. Dentro do ZIP estarão o instalador e a versão portátil, caso a compilação e os testes passem.

## Observações

- O artefato do GitHub Actions fica disponível por 30 dias.
- Se a compilação falhar, abra a execução e consulte os logs. A automação também tenta anexar diagnósticos.
- O arquivo gerado ainda corresponde ao MVP 0.1.0-preview. A compilação bem-sucedida não comprova compatibilidade com todos os jogos nem valida o funcionamento na RX 560; esses testes precisam ser feitos no Windows real.
