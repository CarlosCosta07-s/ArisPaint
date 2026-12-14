# ArisPaint

Software livre de desenho e ilustração para PC (Windows e Linux), escrito em C++17 com Qt 6.

![Janela do ArisPaint](docs/tela.png)

## Recursos

- Interface limpa: a tela ocupa a janela, com barra inferior e painéis que abrem só quando você precisa
- Espaços de trabalho Essencial, Ilustração e Quadrinhos: atalhos contextuais organizados por atividade, sem desativar ferramentas ou remover recursos; a escolha é salva entre sessões
- Borrar (arrasta a tinta), varinha mágica e transformação com alças (mover, redimensionar, girar, inverter) e deformação por malha 3×3 com nove pontos
- Cursores contextuais na transformação: rotação indicada fora da caixa e redimensionamento orientado pelo ângulo atual, além de movimentação e seleção dos pontos da malha
- Histórico independente de desfazer/refazer dentro da ferramenta Transformar, registrando cada ajuste sem sair da ferramenta
- Máscara de recorte, bloqueio de transparência, copiar e colar como camada (sem seleção, copia somente os limites dos pixels desenhados)
- Ajuste numérico da tela: posição, largura, altura e rotação; permite expandir para fora do conteúdo existente, preservando camadas e máscaras no histórico
- Simetria horizontal, vertical e radial (até 16 repetições)
- Girar e espelhar a visão sem alterar o desenho
- Filtros: brilho e contraste, matiz e saturação, balanço de cores por sombras/tons médios/realces com preservação opcional da luminosidade, níveis com pontos preto/branco e gama, curvas por canal, desfoque, nitidez, pintura a óleo com raio e níveis de cor ajustáveis, pixelizar, posterizar, tons de cinza, sépia e inverter cores
- Degradê linear e radial entre as cores principal e secundária, com pré-visualização e suporte a seleções
- Grade de desenho sobreposta à tela, com espaçamento configurável e sem afetar a imagem exportada
- Réguas graduadas em pixels, guias horizontais/verticais configuráveis com encaixe magnético opcional (10 px na tela) e guias de perspectiva com um ponto de fuga, todos independentes da arte
- Imagem de referência flutuante com reposicionamento, escala e opacidade ajustáveis, independente do desenho e da exportação
- Formas preenchidas, cores recentes, paletas nomeadas e persistentes, harmonias cromáticas, importação e exportação de arquivos .gpl, troca visível entre cores principal/secundária e restauração rápida de preto/branco, e ajustes separados para a borracha
- Pincel, lápis de pixel, borracha, balde, conta-gotas, texto com pré-visualização, escolha de fonte, tamanho e alinhamento, linha, retângulo, elipse, polígonos regulares e estrelas de 3 a 12 pontas, seleção retangular, laço livre, laço poligonal por vértices, laço magnético com ajuste a bordas de contraste e seleção global por cor, suavização de bordas (raios de 1 a 32 px) aplicada à pintura, preenchimento, filtros e transformação, expandir/contrair seleção, mover e transformar seleção
- Pressão da caneta em mesas digitalizadoras, com curvas de resposta e limites mínimos configuráveis para tamanho e opacidade; a pressão também pode variar a dureza, a largura dos traços vetoriais e, com a inclinação, achatar as pontas geométricas
- Pontas redonda, quadrada e diamante com rotação e espaçamento ajustáveis; importe pontas personalizadas em PNG com transparência, corte margens vazias, inverta a máscara alfa, espelhe e gire a ponta
- Pincel com dispersão, variação determinística de tamanho, ângulo, matiz, saturação e brilho por carimbo, coleta de cor da camada ou da composição visível sob a ponta, mistura progressiva entre carimbos, afilamento configurável no início e no fim do traço, curvas de pressão linear, sensível, firme e em S, e rotação da ponta pela orientação/inclinação de canetas compatíveis
- Curvas Bézier com vários nós e alças tangentes; arraste pontos já criados para editar a curva, conclua com Enter, clique direito ou duplo clique, ou cancele com Esc. A curva usa as configurações atuais do pincel e entra no histórico como uma única operação
- Retângulo rotacionado de três pontos: arraste para definir o primeiro lado, mova para ajustar a altura perpendicular e clique para aplicar; o contorno ou preenchimento usa a cor e a espessura atuais, com encaixe às guias e uma única etapa de desfazer
- Formas inteligentes opcionais que corrigem traços livres em linhas retas, retângulos alinhados, elipses, polígonos regulares e estrelas, mantendo o resultado em um único passo de histórico
- Texturas repetíveis de papel, tela, grãos e pontos, com intensidade ajustável
- Quatro predefinições prontas de pincéis texturizados na categoria **Texturas**
- Importação de texturas próprias em PNG (preto reduz a tinta, branco mantém a cobertura), inversão rápida da máscara, escala ajustável e persistência nos presets
- Biblioteca de pincéis com miniaturas que refletem a textura, pesquisa com limpeza rápida, contador de resultados, identificação do pincel ativo, categorias personalizadas, duplicação e atualização de predefinições; pré-visualização ao vivo renderizada pelo motor real do pincel e sincronizada com cor e ajustes; ajustes avançados separados em cinco seções com rolagem independente
- Estabilização independente por pincel e borracha, combinando suavização básica com correção constante e reforço automático em movimentos rápidos; valores salvos nos presets
- Camadas com visibilidade, opacidade, modos de mesclagem, duplicar e mesclar
- Máscaras raster por camada: branco revela, preto oculta, cinza controla a transparência; pinte a máscara com pincel, lápis e borracha, inverta, ative/desative e desfaça alterações
- Ajustes não destrutivos por camada: brilho, contraste, matiz, saturação e equilíbrio de cores separado para sombras, meios-tons e realces, com preservação opcional da luminosidade, edição, histórico e persistência; os pixels originais permanecem intactos
- Efeitos não destrutivos por camada: contorno, sombra deslocável com desfoque e brilho com cor, raio e intensidade ajustáveis; parâmetros reeditáveis, desfazíveis e persistidos sem reescrever os pixels originais
- Camadas de ajuste independentes: modificam a composição das camadas abaixo, com opacidade e máscara próprias, sem contar como quadro separado na animação; pintura direta é bloqueada
- Bloqueio independente de edição por camada: protege pixels e máscara sem impedir visibilidade, opacidade, mesclagem ou organização; pode ser desfeito e é persistido no projeto
- Pastas de camadas: agrupar camadas contíguas, recolher/expandir, renomear, ocultar/mostrar em conjunto, mover a pasta inteira e ajustar opacidade real do grupo
- Modo Solo temporário: isola a camada ativa e acompanha a seleção sem alterar as visibilidades salvas ou criar passos no histórico
- Pesquisa por nome combinada a filtros de visibilidade efetiva, máscaras, recorte, bloqueio alfa, bloqueio de edição e etiquetas de cor; respeita pastas recolhidas e não altera o documento
- Reorganização por arrastar e soltar: mova uma ou várias camadas soltas e pastas inteiras como blocos; os grupos permanecem contíguos e cada movimento pode ser desfeito em um passo
- Visibilidade em lote: mostre ou oculte várias camadas e pastas selecionadas em uma única operação de histórico
- Opacidade em lote: ajuste várias camadas e pastas selecionadas de uma vez, preservando a opacidade individual dos membros de pastas selecionadas
- Duplicação em lote: copie camadas soltas e pastas inteiras mantendo a estrutura e com um único passo de desfazer
- Exclusão em lote: remova camadas soltas e pastas completas selecionadas em uma única ação, sem permitir apagar a última camada
- Miniaturas sobre quadriculado, com recuo de pastas, marca de recorte, visualização das máscaras e etiquetas de cor configuráveis pelo menu de contexto; duplo clique renomeia a camada
- Gravação do processo do desenho, com exportação em vídeo AVI (até 1280 px; a gravação não é salva no projeto)
- Cópia de recuperação automática do desenho não salvo, oferecida ao reabrir após um fechamento inesperado
- Simetria de desenho com origem arrastável, eixos de espelho rotacionáveis e até 32 repetições radiais
- Réguas de desenho que conduzem o traço (paralela, radial, círculo/elipse, perspectiva e curva cúbica ajustável por quatro alças)
- Quadros de página para quadrinhos: linhas, colunas, margem, espaço e contorno, criados como uma camada sobre a arte
- Balões de fala: arraste para definir o tamanho e escolha oval, arredondado, pensamento, grito ou caixa de narração, com rabicho e texto que se ajusta sozinho (não são editáveis depois de criados)
- Janelas padronizadas: mesmos botões em português, valores visíveis nos controles e mesmo espaçamento
- Ferramentas organizadas em categorias com pesquisa por nome, categoria ou atalho; busca sem distinção entre maiúsculas/minúsculas e acentos, sem desativar comandos
- Favoritas personalizadas: marque ferramentas pelo menu de contexto e acesse seus atalhos em uma faixa própria, com preferência persistente por usuário
- Ferramentas agrupadas, opções da ferramenta atual sobre a tela e prévia do tamanho do pincel
- Filtros de efeito: contorno, brilho difuso, mapa de degradê, ruído e aberração cromática
- Mais modos de mesclagem: clarear cor, queimar cor, luz direta, luz suave, diferença e exclusão
- Régua de perspectiva com 1, 2 ou 3 pontos de fuga arrastáveis: o traço segue a direção em que você começa
- Abre e exporta PSD (8 bits) com camadas, pastas, máscaras e modos de mesclagem; ajustes de cor por camada são aplicados aos pixels exportados, enquanto camadas de ajuste independentes e efeitos não representáveis são exportados como composição achatada
- Texto e balões continuam editáveis: toque neles com a mesma ferramenta, mesmo depois de mover ou reabrir o projeto
- Retícula e cor da camada como efeitos reeditáveis, sem alterar os pixels
- Camadas de ajuste também com níveis, posterizar e mapa de degradê, em janela organizada por abas
- Animação: cada camada raster ou pasta é um quadro, com linha do tempo, papel de seda, fundo fixo, reprodução e exportação em GIF, AVI ou sequência PNG; camadas de ajuste afetam o conteúdo do quadro sem criar quadros extras
- Ações automáticas: grave uma sequência (camadas e filtros) e repita com um clique, como uma única etapa de desfazer
- Várias páginas no mesmo projeto, com gerenciador de miniaturas (criar, duplicar, excluir, reordenar) e exportação de todas em PNG
- Camadas vetoriais: traços com espessura variável pela pressão da caneta e formas geométricas fechadas (contorno ou preenchimento) editáveis por nós; no editor, mova nós, insira pontos inclusive no segmento de fechamento, altere espessura, cor e preenchimento, e exclua formas; simetria horizontal/vertical com centro e ângulo ajustáveis, repetição radial e borracha simétrica
- Liquefazer: empurrar, inflar, encolher, girar e restaurar, respeitando a seleção
- Biblioteca de materiais: pontos, linhas, hachura, quadriculado, xadrez e linhas de velocidade e foco, com escala, ângulo e cor, preenchendo a seleção em uma camada nova; importe seus próprios padrões
- Retícula (trama de pontos) com espaçamento e ângulo ajustáveis
- Desfazer e refazer (60 passos)
- Recorte da tela à seleção, em todas as camadas e com desfazer/refazer
- Projeto `.aris` versão 18 com pastas, máscaras, bloqueios, objetos editáveis, animação, camadas de ajuste, equilíbrio de cores e efeitos por camada; mantém compatibilidade com projetos das versões 1 a 17
- Limites de segurança: até 32 milhões de pixels por tela e 512 MiB para os dados raster das camadas

## Baixar para Windows

Na aba **Actions** do repositório, abra a execução mais recente do fluxo **Build** e baixe
o artefato **ArisPaint-Windows** (é preciso estar conectado ao GitHub). Ele contém:

- `ArisPaint-Setup.exe`: instalador por usuário, sem exigir permissões de administrador;
- `ArisPaint-Portable.zip`: versão portátil, basta extrair e executar `ArisPaint.exe`.

## Compilar

Requisitos: CMake 3.21+, compilador C++17 e Qt 6.4+.

```bash
# Ubuntu/Debian
sudo apt install cmake g++ qt6-base-dev libgl1-mesa-dev

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
./build/ArisPaint
```

No Windows, instale o [Qt](https://www.qt.io/download-qt-installer-oss) e o Visual Studio
(carga de trabalho C++), ou abra a pasta no Qt Creator.

## Atalhos

| Tecla | Ação |
|---|---|
| B, P, E, G, I, D | Pincel, lápis, borracha, balde, conta-gotas, degradê |
| L, C, R, Shift+R, O, S, F, T, V, H | Linha, curva Bézier, retângulo, retângulo rotacionado, elipse, seleção retangular, laço livre, texto, mover, mão |
| U, W, Ctrl+T, K | Borrar, varinha mágica, transformar, mover referência |
| F4, F5, F6, F7, F8 | Painéis de ferramentas, pincéis, cor, camadas e simetria |
| Ctrl+G | Mostrar ou ocultar a grade de desenho |
| 4, 6, 5, M | Girar a visão, restaurar e espelhar |
| Shift + roda do mouse | Girar a visão |
| Ctrl+C / Ctrl+X / Ctrl+V | Copiar, recortar, colar como camada |
| Enter / Esc | Aplicar / cancelar a transformação |
| `[` e `]` | Diminuir e aumentar o pincel |
| X | Trocar entre a cor principal e a secundária |
| Shift+B | Balão de fala |
| Ctrl+Z / Ctrl+Y | Desfazer / refazer |
| Delete | Apagar pixels selecionados |
| Ctrl+D | Cancelar seleção |
| Roda do mouse | Zoom |
| Espaço + arrastar, ou botão do meio | Mover a visão |
| Botão direito | Pegar cor |
| Shift ao desenhar forma | Ângulos de 45°, quadrado ou círculo |

## Plano de evolução

Consulte [`docs/PLANO_FUNCIONAL.md`](docs/PLANO_FUNCIONAL.md) para acompanhar os sistemas existentes, os recursos em evolução e as próximas etapas.

## Estrutura

- `src/core` — documento, camadas, pincel, preenchimento e arquivos
- `src/ui` — janela, tela de desenho e painéis
- `tests` — testes automatizados

## Licença

[GPL-3.0](LICENSE).
