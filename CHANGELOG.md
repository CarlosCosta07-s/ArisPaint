# Histórico de alterações

A versão estável publicada continua sendo a **v0.2.5**. A versão **0.3.0 está em preparação** e ainda não deve ser tratada como lançamento estável.

## Próxima versão — 0.3.0 (em desenvolvimento)

### Novidades

- **Gerenciador de atalhos:** pesquisa por comandos, categorias e combinações; edição e remoção de atalhos; restauração dos padrões; detecção de conflitos antes de salvar.
- **Gestos de tela:** rotação da visualização com `Shift + Espaço + arrastar`, sem girar os pixels da ilustração; ajuste do tamanho do pincel com `Ctrl + Alt + arrastar`, sem produzir traços.
- **Importação por arrastar e soltar:** soltar uma imagem na tela cria uma nova camada posicionada no centro da área visível; a operação pode ser desfeita.
- **Linha do tempo:** navegação direta por número de quadro sincronizada com a seleção e a reprodução; movimentação de quadros selecionados em bloco, mantendo sua ordem e com desfazer/refazer em um único passo; ajuste de duração em lote com Ctrl/Shift.
- **Biblioteca de referências:** seleção múltipla para adicionar várias imagens salvas ao painel em uma única operação, respeitando os limites de oito referências abertas e do orçamento de pixels da sessão.
- **Conta-gotas configurável:** escolha entre amostrar a tela composta ou somente a camada atual.
- **Menu contextual de camadas ampliado:** ações em seleção múltipla para etiquetar por cor, duplicar, agrupar, reorganizar, desagrupar e excluir camadas e pastas.
- **Seleção em lote mais previsível:** operações no painel preservam a seleção explícita, sem acrescentar automaticamente a camada ativa.

### Validação

A publicação depende da conclusão dos testes automatizados em Windows e Linux, da revisão dos pacotes gerados e de testes manuais de instalação, atualização e abertura/salvamento de projetos. Consulte o [workflow de compilação](.github/workflows/build.yml) para os resultados mais recentes.

## v0.2.5

Consulte as notas e os arquivos da versão estável na [página de releases](https://github.com/CarlosCosta07-s/ArisPaint/releases/tag/v0.2.5).
