# Reconstrução da interface — ArisPaint 0.3.5

## Objetivo

A v0.3.5 é uma atualização dedicada à interface, à estabilidade visual e à qualidade das interações. O trabalho preserva o formato de projeto, o motor de pincéis e os recursos já disponíveis, mas reorganiza a maneira como o usuário encontra e utiliza cada função.

A prioridade é reduzir a curva de aprendizado sem esconder as ferramentas avançadas. Ações frequentes ficam visíveis; controles específicos aparecem junto da tarefa atual; opções menos usadas permanecem acessíveis em painéis organizados.

## Princípios de experiência

- **Clareza antes da densidade:** cada área tem uma função principal e uma hierarquia visual fácil de reconhecer.
- **Ação principal evidente:** criar, abrir, importar, desenhar, reproduzir e exportar não devem exigir exploração de menus profundos.
- **Opções contextuais:** os ajustes mudam conforme a ferramenta ou o modo ativo, sem duplicar controles em vários lugares.
- **Descoberta gradual:** nomes explícitos, dicas úteis e atalhos visíveis; configurações avançadas não ocupam o espaço inicial de quem está começando.
- **Consistência:** galerias, diálogos, painéis, timeline e janelas de prévia compartilham espaçamento, tipografia, cores, foco e comportamento de controles. A identidade visual da v0.3.5 usa superfícies azul-ardósia, contornos frios e azul-ciano apenas para seleção e ações importantes.
- **Responsividade:** painéis devem recolher ou reorganizar-se sem comprimir a tela de desenho ou esconder comandos essenciais.

## Estrutura visual pretendida

### Galeria
- Navegação lateral persistente para Galeria, Recentes e Favoritos, separada da área de projetos e compactada automaticamente em janelas menores.
- Cabeçalho compacto com busca, ordenação e seleção; local de armazenamento separado na navegação lateral.
- Ações para criar, importar e gerenciar projetos reunidas na faixa inferior, com atalhos e estado contextual. A janela pode ser reduzida até 720 px de largura sem perder a navegação principal.
- Grade de projetos com miniaturas proporcionais, nome, data e estado de seleção.
- Estado vazio com uma chamada principal para criar o primeiro documento e uma ação secundária para importar.

### Criação de documento
- Categorias em abas separadas para ilustração, animação, quadrinhos e impressão, com descrições curtas para orientar a escolha.
- Predefinições com finalidade e dimensões legíveis.
- Prévia de proporção e orientação atualizada imediatamente.
- Dimensões, fundo e transparência agrupados num único bloco, com contagem estimada de megapixels atualizada em tempo real.
- Configurações avançadas recolhidas por padrão, sem retirar o acesso a elas.

### Área de desenho
- Canvas como elemento central e com a maior área disponível.
- Trilho de ferramentas à esquerda: no espaço Básico, ícones acompanhados de nomes; nos espaços avançados, barra compacta de ícones para ampliar a área do canvas.
- Barra superior enxuta para arquivo, desfazer/refazer, zoom, visualização e espaço de trabalho.
- Barra contextual próxima ao canvas para os ajustes usados pela ferramenta atual.
- Painéis de cor, pincéis, camadas, navegador e referências organizados à direita, com recolhimento e restauração previsíveis. No espaço Básico, Cor e Camadas ficam visíveis desde a abertura; ajustes avançados de pincel aparecem quando solicitados.
- Timeline inferior exibida quando o documento estiver em modo de animação.
- Estados claros para desenho, seleção, transformação, reprodução, salvamento e gravação.

### Desenho e resposta do traço
- Preservar amostras e pressão recebidas da caneta, sem depender da taxa de atualização da tela.
- Separar suavização temporal, correção constante e correção dependente da velocidade.
- O predefinido inicial Pincel básico usa estabilização moderada de 35%; presets personalizados e dados antigos continuam preservando seus próprios valores.
- Manter a previsão visual independente dos pontos realmente gravados.
- Evitar que a prévia redesenhe áreas maiores que as necessárias.
- Evitar apagamento de fundo redundante durante a pintura.
- Rever a continuidade entre início, movimento e soltura para que o último ponto não fique truncado.
- Permitir configurações por pincel com valores compreensíveis e uma opção simples para iniciantes. O controle de estabilização deve explicar claramente o compromisso entre resposta imediata e suavização.

### SpeedPaint
- Prévia grande e estável, com proporção preservada.
- Controles de reproduzir/pausar, reiniciar e navegar por quadros ficam numa faixa de transporte; velocidade e repetição ficam numa faixa própria.
- Timeline com capítulos, marcadores e navegação por tempo.
- Arrastar a posição deve interromper a reprodução sem saltos inesperados e retomar a partir do ponto selecionado.
- A prévia desenha o frame original diretamente no widget, sem gerar um QPixmap escalado a cada tick. Usa interpolação rápida durante a reprodução e suave ao pausar, buscar ou navegar manualmente.
- Decodificação e atualização visual devem ser separadas da medição do tempo para que quadros lentos não alterem a duração total.

### Animação quadro a quadro
- Timeline com hierarquia clara para quadros, camadas, seleção e duração. Transporte, FPS, modo de repetição e navegação por número ficam em grupos separados. A divisão entre canvas e timeline pode ser arrastada ou recolhida para ajustar o espaço de trabalho.
- Reprodução com relógio monotônico e atualização temporal precisa.
- Prévia maior sem alterar o quadro editado, desenhando a imagem original diretamente no widget com interpolação rápida durante a reprodução e suave ao pausar ou buscar.
- Papel de seda com controles acessíveis de quadros anteriores/posteriores, opacidade e cor.
- Comandos de adicionar, duplicar, excluir, mover e ajustar duração agrupados.
- Áudio e exportação mantidos em áreas específicas para não sobrecarregar o fluxo básico.


### Modo Básico do espaço de trabalho

O espaço **Básico** apresenta primeiro as ferramentas de uso mais frequente e oculta temporariamente algumas opções especializadas do trilho lateral. A biblioteca de ferramentas permanece visível e mantém acesso a todas as ferramentas; os espaços Ilustração e Quadrinhos exibem o conjunto completo. Os separadores laterais são ajustados para não deixar divisões vazias.

## Fundação técnica iniciada nesta versão

- Centralizar métricas visuais e durações de interação no tema compartilhado.
- Usar alvos de interação consistentes nas ferramentas e controles frequentes.
- Marcar o canvas como superfície opaca porque o evento de pintura cobre integralmente a região danificada.
- Desenhar frames de playback diretamente no canvas, sem alocação e cópia de uma imagem temporária por atualização.
- Usar temporizadores precisos nas reproduções de animação e SpeedPaint.
- Manter relógios monotônicos como fonte da posição temporal; temporizadores apenas solicitam atualização de tela.
- Preservar repintura por região e os dados incrementais do motor de pincéis.

## Fora do escopo

A v0.3.5 não tem como objetivo acrescentar ferramentas de pintura, novos formatos de projeto ou novos efeitos. Recursos já existentes serão preservados e poderão ser reorganizados visualmente, mas mudanças de comportamento que afetem compatibilidade devem ser evitadas.

## Plano de validação

- Testes automatizados de núcleo, interface, biblioteca e atualizador em Windows e Linux.
- Testes de regressão para abrir, editar, salvar e reabrir projetos existentes.
- Verificação de uso com mouse e mesa digitalizadora.
- Verificação de janelas redimensionadas e escalas de tela diferentes.
- Testes de reprodução, pausa, reinício, busca e mudança de velocidade em animações e SpeedPaint.
- Verificação de que a prévia não altera os dados editáveis ou o histórico do documento.
