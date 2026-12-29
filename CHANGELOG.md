# Histórico de alterações

A versão estável publicada continua sendo a **v0.2.5** até a publicação da release **v0.3.0**. A candidata concluiu a validação automatizada em Windows e Linux e está pronta para publicação.

## Próxima versão — 0.3.0 (candidata pronta para lançamento)

- **Gerenciador de atalhos:** pesquisa por comandos, categorias e combinações; edição e remoção de atalhos; restauração dos padrões; detecção de conflitos antes de salvar.
- **Gestos de tela:** rotação da visualização com `Shift + Espaço + arrastar`, sem girar os pixels da ilustração; ajuste do tamanho do pincel com `Ctrl + Alt + arrastar`, sem produzir traços.
- **Importação por arrastar e soltar:** soltar uma imagem na tela cria uma nova camada posicionada no centro da área visível; a operação pode ser desfeita.
- **Linha do tempo:** navegação direta por número de quadro sincronizada com a seleção e a reprodução; movimentação de quadros selecionados em bloco, mantendo sua ordem e com desfazer/refazer em um único passo; ajuste de duração em lote com Ctrl/Shift.
- **Biblioteca de referências:** seleção múltipla para adicionar várias imagens salvas ao painel em uma única operação, respeitando os limites de oito referências abertas e do orçamento de pixels da sessão.
- **Conta-gotas configurável:** escolha entre amostrar a tela composta ou somente a camada atual.
- **Menu contextual de camadas ampliado:** ações em seleção múltipla para etiquetar por cor, duplicar, agrupar, reorganizar, desagrupar e excluir camadas e pastas.
- **Seleção em lote mais previsível:** operações no painel preservam a seleção explícita, sem acrescentar automaticamente a camada ativa.
- **Referências com transformações independentes:** cada imagem mantém sua própria posição, escala e opacidade ao alternar entre referências abertas.

### Validação automatizada concluída

A execução **Build #1496** foi concluída com sucesso nos dois sistemas:

- **Windows 2022:** compilação aprovada; `test_core`, `test_ui`, `test_library` e `test_updater` aprovados (4/4); instalador e pacote portátil gerados; runtime MSVC validado.
- **Ubuntu 24.04:** compilação aprovada; os mesmos quatro grupos de testes aprovados (4/4); pacote Linux gerado e dependências verificadas no runner.
- Os três pacotes de distribuição foram extraídos dos artefatos do CI e tiveram estrutura, integridade ZIP/TAR e hashes SHA-256 conferidos. Os hashes estão em [SHA256SUMS.txt](docs/releases/SHA256SUMS.txt).

### Verificação pós-lançamento

Os testes manuais de instalação, atualização e uso serão realizados **depois da publicação** da v0.3.0. Eles não são um bloqueio prévio de lançamento. A validação pós-release cobrirá:

- Instalação e inicialização do instalador Windows.
- Extração e execução da versão portátil Windows.
- Instalação das dependências documentadas e inicialização do pacote Linux.
- Abertura, edição, salvamento e reabertura de projetos `.aris` de versões anteriores.
- Identificação da nova versão pelo atualizador e verificação do SHA-256 dos pacotes.
- Exportação de animações e SpeedPaint, incluindo os formatos que dependem do FFmpeg.

Problemas encontrados nessa etapa serão registrados e priorizados para correções de manutenção, sem confundir a validação pós-lançamento com a aprovação automatizada necessária antes da publicação.

## v0.2.5

Consulte as notas e os arquivos da versão estável na [página de releases](https://github.com/CarlosCosta07-s/ArisPaint/releases/tag/v0.2.5).
