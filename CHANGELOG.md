# Histórico de alterações

A versão estável publicada continua sendo a **v0.2.5**. A **v0.3.0 passou pela compilação e pelos testes automatizados em Windows e Linux** e já possui pacotes gerados. A publicação aguarda a verificação manual de instalação e inicialização dos pacotes.

## Próxima versão — 0.3.0 (candidata a lançamento)

- **Gerenciador de atalhos:** pesquisa por comandos, categorias e combinações; edição e remoção de atalhos; restauração dos padrões; detecção de conflitos antes de salvar.
- **Gestos de tela:** rotação da visualização com `Shift + Espaço + arrastar`, sem girar os pixels da ilustração; ajuste do tamanho do pincel com `Ctrl + Alt + arrastar`, sem produzir traços.
- **Importação por arrastar e soltar:** soltar uma imagem na tela cria uma nova camada posicionada no centro da área visível; a operação pode ser desfeita.
- **Linha do tempo:** navegação direta por número de quadro sincronizada com a seleção e a reprodução; movimentação de quadros selecionados em bloco, mantendo sua ordem e com desfazer/refazer em um único passo; ajuste de duração em lote com Ctrl/Shift.
- **Biblioteca de referências:** seleção múltipla para adicionar várias imagens salvas ao painel em uma única operação, respeitando os limites de oito referências abertas e do orçamento de pixels da sessão.
- **Conta-gotas configurável:** escolha entre amostrar a tela composta ou somente a camada atual.
- **Menu contextual de camadas ampliado:** ações em seleção múltipla para etiquetar por cor, duplicar, agrupar, reorganizar, desagrupar e excluir camadas e pastas.
- **Seleção em lote mais previsível:** operações no painel preservam a seleção explícita, sem acrescentar automaticamente a camada ativa.

### Validação automatizada

- Compilação aprovada em Windows 2022 e Ubuntu 24.04.
- Os quatro grupos de testes (`test_core`, `test_ui`, `test_library` e `test_updater`) passaram nas duas plataformas.
- Os pacotes de Windows e Linux foram gerados; o pacote Linux teve suas instruções e dependências dinâmicas verificadas.
- O workflow de manutenção da política `main-only` foi aprovado.

Execução: [Build #1493](https://github.com/CarlosCosta07-s/ArisPaint/actions/runs/52592899037).

### Verificações manuais antes da publicação

- Instalar o Windows Setup em um Windows limpo e conferir inicialização, atalhos e preservação de dados ao atualizar a instalação v0.2.5.
- Extrair e executar o pacote portátil Windows em uma pasta sem instalação prévia.
- Instalar as dependências descritas no `LEIA-ME.txt` em Ubuntu 24.04 e abrir o pacote Linux.
- Abrir, salvar e reabrir um projeto `.aris` em cada plataforma.
- Depois de publicar a release, confirmar que o atualizador identifica os três pacotes e valida o digest SHA-256 dos arquivos.

Até essas verificações serem concluídas, a versão estável permanece na **v0.2.5**. A v0.3.0 ainda não foi marcada nem publicada como release.

## v0.2.5

Consulte as notas e os arquivos da versão estável na [página de releases](https://github.com/CarlosCosta07-s/ArisPaint/releases/tag/v0.2.5).
