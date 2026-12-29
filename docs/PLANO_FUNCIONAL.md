# Plano de evolução funcional

Este documento organiza a expansão do ArisPaint por sistemas completos. Um recurso só será marcado como concluído quando tiver interface utilizável, integração com o documento, histórico consistente, persistência quando aplicável e testes automatizados.

## Diretriz da v0.3.0 — estabilização e acabamento

A v0.3.0 prioriza consolidar os sistemas já presentes. O objetivo não é aumentar rapidamente a quantidade de ferramentas, mas fazer com que cada recurso existente seja previsível, consistente, recuperável e confiável para uso prolongado. Novos subsistemas ficam em segundo plano enquanto houver regressões ou fluxos incompletos nos recursos atuais.

### Critérios de qualidade por área

- **Pintura e ferramentas básicas:** pincel, lápis, borracha, preenchimento, conta-gotas, formas e curvas devem responder de forma consistente a mouse e caneta; pressão, inclinação, estabilização, prévia do cursor e atalhos precisam manter o mesmo resultado entre sessões.
- **Canvas e seleção:** zoom, rotação, espelhamento, navegação, réguas, simetria, seleção, transformação e encaixe devem respeitar coordenadas, limites da tela e uma única etapa coerente de histórico por operação.
- **Camadas e composição:** grupos, visibilidade, opacidade, recorte, máscaras, efeitos e ajustes não destrutivos devem permanecer corretos na prévia, composição final, desfazer/refazer, salvamento e reabertura.
- **Biblioteca e documentos:** criar, importar, abrir, duplicar, renomear, organizar, salvar e recuperar projetos não pode causar perda silenciosa de dados; arquivos antigos precisam continuar abrindo.
- **Animação:** criar, duplicar, excluir e reordenar quadros; navegação direta por número, seleção, duração, FPS, fundo fixo, papel de seda, reprodução, repetição e áudio precisam corresponder ao resultado exportado. A navegação deve permanecer sincronizada com a seleção visual e com o quadro exibido durante a reprodução. A movimentação em lote deve manter a ordem dos quadros, pastas e camadas internas; atingir um limite deve cancelar o lote inteiro, e a operação completa deve ser desfeita em um único passo. GIF, AVI, MP4, WebM e sequência PNG devem ser verificados separadamente.
- **Speedpaint:** gravação, pausas, linha do tempo, navegação, estados editáveis, arquivos de processo, recuperação e exportação precisam preservar a ordem e os tempos da sessão, inclusive em arquivos interrompidos ou inválidos.
- **Confiabilidade geral:** operações de arquivo devem evitar substituir resultados válidos por saídas incompletas; limites de memória, cancelamentos, mensagens de erro e recuperação devem ser testados em situações de falha.

### Bloqueios para a versão estável

A versão só deve ser publicada depois que a compilação e todos os testes automatizados passarem em Windows e Linux. Cada correção de regressão deve incluir um teste reproduzível. Também é necessário verificar abertura de projetos de versões anteriores, exportações em seus formatos declarados e recuperação após encerramento inesperado. Problemas conhecidos que possam perder trabalho do usuário bloqueiam a publicação.

### Cobertura de estabilização acrescentada

- **Máscaras:** a miniatura indica visualmente quando a máscara está desativada, sem retirar o acesso à edição. A dica da camada diferencia a máscara ativa da preservada, mas fora da composição.
- **Composição e `.aris`:** teste integrado combina máscara na camada-base e na camada recortada, opacidades parciais e vínculo explícito da base. A composição é comparada antes e depois de salvar e reabrir o projeto.
- **Speedpaint:** ao compactar quadros, capítulos e snapshots acompanham a mesma origem temporal. Estados anteriores ao primeiro quadro preservado são descartados; os estados restantes continuam associados ao tempo correto e são verificados após salvar e reabrir o arquivo de processo.

## 0. Espaços de trabalho e organização da interface

**Já existe:** biblioteca de ferramentas organizada em abas por tarefa (Desenho, Seleção, Formas e Outros), com pesquisa por nome, categoria ou atalho. Favoritas podem ser adicionadas pelo menu de contexto, aparecem em uma faixa dedicada e permanecem salvas entre sessões. A busca ignora diferenças entre maiúsculas/minúsculas e acentuação, filtra visualmente os botões sem desativar ações ou atalhos, e oferece estado vazio quando não há resultados.

**Já existe:** seletor persistente entre os espaços Essencial, Ilustração e Quadrinhos. O modo Essencial mantém à vista os controles fundamentais; Ilustração revela os atalhos de precisão e visualização; Quadrinhos acrescenta acesso direto à criação de quadros de página e balões. A mudança de espaço organiza apenas os atalhos da barra superior: ferramentas, menus, comandos e atalhos de teclado continuam disponíveis.

## 1. Motor de desenho e pincéis

**Já existe:** pincel, lápis, borracha, pressão de tamanho, estabilização básica e individual por pincel, correção constante e reforço de correção conforme a velocidade do traço, previsão visual global com opção para desativá-la individualmente em cada predefinição, pontas geométricas e personalizadas, rotação manual, espaçamento, dispersão, variação determinística de tamanho, ângulo, matiz, saturação e brilho por carimbo, afilamento ajustável no início e no fim, texturas repetíveis e próprias, simetria, biblioteca e predefinições persistentes.

**Já existe:** pressão controlando tamanho e opacidade com curvas linear, sensível, firme e em S; gráficos editáveis e independentes de resposta à pressão para tamanho e opacidade em cada predefinição; limites mínimos independentes e configuráveis para tamanho e opacidade sob baixa pressão; dureza das pontas geométricas também pode variar com a pressão. A intensidade e a direção da inclinação podem achatar as pontas geométricas até uma espessura mínima configurável. As novas dinâmicas são opcionais, persistidas nas predefinições e compatíveis com presets antigos; pontas PNG preservam sua máscara original. A rotação da ponta acompanha a direção do traço, orientação e inclinação reportadas por canetas compatíveis; há correção constante e correção adicional proporcional à velocidade.

**Já existe:** painel de ajustes dos pincéis dividido em cinco áreas com rolagem própria (ponta, dinâmica, fluxo e tinta, textura, pressão e estabilização), além de contador de resultados, limpeza rápida da busca e identificação do pincel ativo na biblioteca.

**Já existe:** pré-visualização ao vivo renderizada pelo mesmo motor `Stroke` usado no desenho. A amostra acompanha cor principal, tamanho, opacidade, geometria da ponta, textura, dispersão, variações de cor/tamanho/ângulo, pressão e mistura, atualizando quando os controles da interface mudam. A coleta de cor usa uma superfície ilustrativa, não a camada real do documento; a estabilização atua no percurso de entrada do gesto e não é simulada nessa amostra estática.

**Já existe:** coleta ajustável de cor da camada atual ou da composição visível (com máscaras, opacidade e modos de mesclagem), mistura progressiva entre carimbos do mesmo traço, persistidas nos presets e compatíveis com afilamento.

**Próximos recursos:** simulação mais avançada de aquarela e óleo, com difusão, água e acúmulo de pigmento nas bordas; amostragem de composição em tempo real durante a pincelada.

## 2. Ferramentas de desenho e precisão

**Já existe (vetor):** camadas vetoriais desenhadas com pincel e lápis, com espessura variável conforme a pressão e as curvas de resposta configuradas para o pincel. Cada nó guarda sua largura, preservada pela simplificação geométrica, pelo salvamento e pela edição posterior. É possível mover nós, inserir pontos por duplo clique com interpolação da espessura, remover pontos e traços, alterar cor e redimensionar o perfil de espessura proporcionalmente. A simetria horizontal e vertical e a repetição radial usam o mesmo centro e ângulo ajustáveis no canvas, tanto para o pincel quanto para a borracha; a borracha replica o gesto pelos mesmos eixos e remove os traços vetoriais correspondentes. Cópias coincidentes são deduplicadas para evitar sobreposição e acúmulo de opacidade. Linhas, retângulos, elipses, polígonos e estrelas podem ser criados como geometrias fechadas, com contorno ou preenchimento, permanecendo editáveis pelos nós e pelo editor vetorial; o preenchimento pode ser ligado ou desligado no editor, e pontos podem ser inseridos inclusive no segmento de fechamento. O formato de objeto inclui extensões opcionais: traços antigos sem perfil continuam sendo lidos com espessura uniforme e objetos sem metadados de forma permanecem compatíveis. As alterações entram no histórico. Pintar com outras ferramentas transforma a camada em desenho comum.

**Já existe (vetor):** exportação SVG do conteúdo vetorial (`Exportar imagem…` → SVG vetorial). Cada camada vetorial visível vira um grupo com sua opacidade, modo de mesclagem equivalente no CSS e a ordem da pilha; pastas viram grupos isolados com a opacidade da pasta. A geometria é a mesma que o desenho usa (`VectorLayer::outline`), inclusive a largura variável por nó. Pixels, máscaras, recortes, efeitos, ajustes e modos de mesclagem sem equivalente não são representáveis: a interface lista o que ficou de fora. O arquivo é gravado de forma atômica.

**Planejado (vetor):** curvas Bézier como objetos vetoriais.

**Já existe:** linha, retângulo, elipse, polígonos regulares e estrelas configuráveis de 3 a 12 lados/pontas, formas preenchidas, reconhecimento opcional de linhas, retângulos alinhados e elipses a partir de traços livres, degradê linear/radial, réguas, grade, guias horizontais/verticais, guia de perspectiva de um ponto e referência visual.

**Já existe:** réguas paralela, radial, elíptica, curva cúbica ajustável por quatro alças e de perspectiva (1, 2 e 3 pontos) que conduzem o traço do pincel, lápis e borracha. Na régua curva, o cursor é projetado no ponto mais próximo da curva e os movimentos rápidos são subdivididos para manter o traço aderente ao percurso.

**Já existe:** encaixe magnético opcional às guias visíveis, aplicado a pincel, lápis, borracha, formas, degradê, seleção, balão e texto. A tolerância é de 10 px na tela e permanece consistente com zoom, rotação e espelhamento da visão; a preferência é persistida nas configurações.

**Já existe:** ferramenta de curvas Bézier com nós sucessivos, alças tangentes e edição posterior dos pontos por arrasto, prévia no canvas, suporte às configurações atuais do pincel, pressão da caneta, encaixe às guias e aplicação em uma única operação de histórico.

**Já existe:** reconhecimento opcional de polígonos regulares e estrelas de 3 a 12 pontas a partir de traços fechados, com filtragem de cantos para não confundir curvas suaves com formas poligonais.

**Já existe:** retângulo rotacionado definido por três pontos, com prévia, opção de preenchimento, encaixe às guias e aplicação em uma única operação de histórico.

**Já existe:** simetria com origem reposicionável por arraste, rotação dos eixos de espelho, reinício rápido ao centro da página e repetição radial configurável de 1 a 32.

**Já existe:** cores independentes para a régua comum e a régua de simetria, ajustáveis no menu da régua, registradas no histórico e persistidas por obra no formato `.aris` versão 7. Projetos anteriores continuam abrindo com as cores padrão.

## 3. Seleção e transformação

**Já existe:** seleção retangular, laço livre, laço poligonal por vértices, laço magnético ajustado a bordas de contraste da composição visível, seleção global por cor em regiões desconectadas, varinha por região, expansão/contração de contorno em 1 ou 5 px, suavização raster de borda com raios configuráveis, integrada a pintura, borracha, formas, texto, preenchimento, filtros, cópia e transformação, mover, recortar, inverter, girar e redimensionar.

**Já existe:** transformação em malha 3×3, com nove pontos arrastáveis, prévia e aplicação em uma única etapa de histórico.

**Já existe:** liquefação da camada (empurrar, inflar, encolher, girar e restaurar) com pré-visualização, respeito à seleção e desfazer.

**Já existe:** texto e balões em camadas próprias, reeditáveis (inclusive depois de mover e de salvar) enquanto os pixels não forem alterados.

**Planejado:** deformação livre.

**Já existe (animação):** linha do tempo com um quadro por camada raster ou pasta, adicionar, duplicar, excluir e reordenar com desfazer, seleção múltipla de quadros e alteração de suas durações em lote com uma única etapa de histórico, duração individual, papel de seda ajustável por quantidade de quadros, fundo fixo e FPS persistidos. A reprodução oferece repetição contínua, ida e volta sem duplicar os quadros das extremidades e execução única. A reprodução e sua janela de prévia calculam a posição dos quadros por relógio monotônico e temporizador preciso, evitando o desvio acumulado da divisão inteira de milissegundos por FPS. A exportação produz GIF, AVI, MP4, WebM e sequência PNG; até oito faixas de áudio podem ser reordenadas e ter início na linha do tempo, recorte da origem, volume e transições de entrada e saída configurados para os vídeos compatíveis. Camadas de ajuste independentes não contam como quadros e são incluídas somente quando afetam o conteúdo do quadro.

**Já existe (papel de seda):** ativação persistente, cores e opacidades independentes para quadros anteriores e seguintes; a opacidade diminui gradualmente de acordo com a distância do quadro atual. Essas opções ficam no projeto e são restauradas ao reabrir.

**Já existe (áudio):** faixas apresentadas em uma régua alinhada à duração do vídeo, com seleção visual, movimentação dos clipes por arraste, recorte pelas bordas e indicação de volume e transições. Os fades de entrada e saída também podem ser criados a partir de zero e ajustados arrastando seus controles diretamente dentro do clipe; as linhas de referência mostram os limites atuais das transições. Os ajustes feitos na régua permanecem sincronizados com os campos numéricos e são salvos junto das configurações da animação.

**Já existe (áudio):** cada faixa contém clipes independentes. O mute e o volume da faixa afetam todos os seus clipes; cada clipe mantém seu próprio volume, mute, posição, recorte e fades. O volume geral da animação também é aplicado na exportação. A configuração das faixas e clipes é persistida no `.aris` versão 27, o encaixe magnético na versão 28 e as identidades persistentes das camadas e bases de recorte na versão 29, preservando a leitura dos projetos anteriores.

**Já existe (áudio):** clipes podem ser duplicados e o arquivo de origem pode ser substituído sem perder posição, recortes, volume, mute ou fades. Cada clipe continua em uma faixa independente no modelo atual.

**Já existe (áudio):** a régua inclui zoom por controle e Ctrl + roda do mouse, rolagem horizontal, altura ajustável das faixas e encaixe magnético ao cursor e às extremidades de outros clipes da mesma faixa. Formas de onda reais são extraídas de maneira assíncrona pelo FFmpeg quando disponível; sem FFmpeg, a régua preserva a edição sem inventar uma forma de onda.

**Já existe (prévia de áudio):** a janela de prévia reproduz os clipes sincronizados ao relógio da animação, incluindo posição inicial, recorte da origem, mute de faixa/clipe, volumes e fades. O áudio pode ser desativado sem interromper a prévia visual; a reprodução usa Qt Multimedia e limita o ganho de monitoramento ao intervalo aceito pelo dispositivo de áudio. A exportação continua usando o ganho integral configurado.

**Já existe (duração dos clipes):** o painel detecta a duração de arquivos RIFF/WAVE diretamente pelos metadados do contêiner, sem exigir um codec instalado; nos demais formatos, usa Qt Multimedia, sem depender do FFmpeg para estimar a duração. A linha do tempo ajusta automaticamente a extensão visual de cada clipe ao fim do arquivo quando não há um corte final manual; a seleção também informa a duração total e o trecho efetivamente utilizado. Os resultados são reutilizados por arquivo durante a edição e o painel apresenta um estado explícito quando o arquivo está ausente ou o formato não pode ser lido. A extração de formas de onda continua usando FFmpeg quando disponível.

**Próximo refinamento (áudio):** detecção e tratamento de metadados incompletos em arquivos de áudio variáveis ou com duração desconhecida.

## 4. Camadas e composição

**Já existe:** camadas raster, grupos, recolher/expandir, visibilidade, modo Solo temporário sem alterar visibilidades persistidas, opacidade individual e de grupo, recorte, bloqueio alfa, bloqueio individual de edição e bloqueio herdado por pasta, modos de mesclagem, mesclar, duplicar e reordenar. A seleção múltipla pode mover camadas soltas e pastas completas uma posição por vez ou diretamente para o topo/base da pilha, sempre em uma única etapa de histórico, mantendo pastas inteiras, o fundo fixo e a seleção após a movimentação. Também pode alterar visibilidade, opacidade, modo de mesclagem das camadas, recorte, bloqueio alfa, bloqueio de edição, etiquetas de cor e ativação das máscaras existentes de camadas soltas ou membros das pastas em uma única etapa de histórico. Um resumo dinâmico da seleção diferencia pastas e camadas avulsas, sem contar novamente os membros já representados pelo cabeçalho de uma pasta. O bloqueio em lote preserva os bloqueios individuais dos membros ao alterar uma pasta e não permite remover isoladamente a proteção herdada por um filho. Camadas de ajuste são ignoradas no recorte e no bloqueio alfa; máscaras de ajuste existentes também podem ser ativadas ou desativadas. Uma pasta bloqueada protege todos os membros: impede edição de pixels e máscaras, filtros, mesclagem, exclusão e movimentação do conjunto, sem impedir visibilidade, opacidade e configurações não destrutivas da camada. A lista combina pesquisa por nome com filtros de visibilidade efetiva, máscaras, recorte, bloqueio alfa, bloqueio de edição e etiquetas, inclusive dentro de pastas; filtrar não modifica a obra nem seu histórico. Nas camadas com máscara, clicar na miniatura estreita alterna para a edição da máscara e clicar na miniatura principal retorna aos pixels; um contorno azul identifica o alvo ativo. Na composição, as bases de recorte são pré-calculadas em uma passagem linear, ignorando camadas recortadas e nós de ajuste ao localizar a base herdada. Quando várias camadas utilizam a mesma base, a imagem processada é reutilizada somente durante aquela composição, sem cache persistente ou alteração do formato `.aris`.

**Já existe:** máscaras raster por camada, edição com pincel/lápis/borracha, controle de visibilidade, inversão, criação branca ou a partir da seleção (revelar/ocultar), preservando a cobertura parcial de seleções suavizadas, aplicação destrutiva à camada raster com preservação da composição e histórico de desfazer/refazer, além de persistência no projeto `.aris`. A aplicação é bloqueada para máscaras desativadas, camadas de ajuste, objetos editáveis e camadas com efeitos ou ajustes ativos, evitando perda de semântica desses recursos. O bloqueio individual protege pixels e máscaras e impede apagar ou mover a camada; o bloqueio da pasta é herdado por todos os membros e protege também a estrutura do grupo. O estado de bloqueio individual é persistido desde a versão 8 e o bloqueio de pasta desde a versão 20; projetos anteriores continuam abrindo com pastas desbloqueadas.

**Já existe:** ajustes não destrutivos por camada para brilho, contraste, matiz, saturação e equilíbrio de cores separado para sombras, meios-tons e realces, com preservação opcional da luminosidade. Camadas de ajuste independentes aplicam os mesmos parâmetros à composição abaixo de sua posição. Os nós de ajuste têm opacidade e máscara próprias, não aceitam pintura direta, entram no histórico e são persistidos no formato .aris versão 13, mantendo a leitura de projetos anteriores. Não contam como quadros separados na animação; cada quadro inclui apenas os ajustes que afetam o conteúdo selecionado. A exportação PSD com esses nós achata a composição para preservar a aparência. A versão 17 acrescenta níveis, posterizar e mapa de degradê aos ajustes.

**Já existe:** efeitos não destrutivos por camada para contorno, sombra com deslocamento e desfoque e brilho difuso com cor, raio e opacidade. Os controles são reeditáveis, fazem parte do histórico e são persistidos no formato `.aris` versão 15, que mantém leitura de projetos das versões 1 a 14. Os pixels originais permanecem intactos. A versão 16 acrescenta retícula de pontos e cor da camada como efeitos, organizados em abas na mesma janela. O PSD é achatado quando esses efeitos não podem ser representados como recursos editáveis.

**Já existe (núcleo e interface):** cada camada possui identidade persistente e o compositor aceita uma referência explícita para a base de recorte. O vínculo é mantido quando camadas são reordenadas e duplicadas, é salvo no `.aris` versão 29 e migra automaticamente projetos anteriores do recorte posicional para a base herdada mais próxima. O painel de camadas oferece um seletor com as bases raster válidas abaixo da camada ativa; a escolha é desfeita/refeita e gravada em ações automáticas. O núcleo rejeita referências para camadas acima, de ajuste ou que já sejam recortadas. As miniaturas agora diferenciam a camada recortada da base que fornece sua máscara: a base recebe um selo azul com a quantidade de dependentes, e a linha da camada-base usa um resumo compacto para não competir com os demais estados. A dica de contexto conserva os nomes completos das camadas dependentes. A relação é resolvida em lote durante a atualização da lista, sem repetir buscas pela pilha. **Em desenvolvimento:** conexão gráfica contínua entre as miniaturas, mais modos de composição e visualizações avançadas.

## 5. Cor, paletas e preenchimento

**Já existe:** seletor de cor, cores principal/secundária com botões visíveis para trocar e restaurar preto/branco, cores recentes, paletas nomeadas persistentes com coleções iniciais e personalizadas, degradês, balde com tolerância e opção de considerar todas as camadas.

**Já existe:** conta-gotas com amostragem média configurável (1×1, 3×3, 5×5, 9×9 e 15×15), considerando a composição visível e ignorando pixels transparentes.

**Já existe:** fechamento configurável de pequenas aberturas para o balde e a varinha mágica, com raio de 1 a 3 pixels e opção padrão desativada.

**Já existe:** importação e exportação de paletas no formato `.gpl`.

**Já existe:** geração de harmonias complementares, análogas, tríades, tétrades e monocromáticas dentro de paletas personalizadas.

**Planejado:** correspondência de cor por imagem e detecção de lacunas com controle mais avançado.

## 6. Filtros e correção de imagem

**Já existe:** brilho/contraste, matiz/saturação, balanço de cores independente em sombras, tons médios e realces com preservação opcional da luminosidade, níveis, curvas por canal, desfoque, nitidez, pintura a óleo com raio de amostra e níveis de cor ajustáveis, pixelização, posterização, tons de cinza, sépia e inversão.

**Já existe:** curvas de tons com editor interativo, pontos de controle, canais RGB individuais e prévia antes da aplicação.

**Já existe:** contorno, brilho difuso, mapa de degradê, ruído e aberração cromática.

**Planejado:** detecção de bordas e filtros não destrutivos.

## 7. Materiais e referências

**Já existe:** painel flutuante de referências com até oito imagens por sessão, navegação sequencial e faixa horizontal de miniaturas para seleção direta, com prévias e nomes das referências abertas, além de posição/escala/opacidade independentes, espelhamento horizontal e vertical, rotação em 90° nos dois sentidos e rotação livre configurável de −180° a 180° com preservação do centro, escala e opacidade, restauração da orientação original e captura de cores com amostra persistente, leitura HEX/RGB e cópia rápida dos dois formatos; posição X/Y e escala também podem ser ajustadas numericamente e permanecem sincronizadas com o arraste na tela. O modo de prévia mostra a composição completa da tela e também permite capturar cores sem alterar a ilustração. A soma das referências possui limite de 32 milhões de pixels por sessão. A biblioteca local salva imagens em PNG, preserva nome e integridade por SHA-256, apresenta miniaturas, busca por nome, categoria ou dimensões, ordenação alfabética crescente/decrescente e por resolução crescente/decrescente, miniaturas com dimensões visíveis e renomeação de imagens e categorias editáveis (Geral, Personagens, Cenários, Poses e Texturas), seleção múltipla para adicionar várias imagens salvas ao painel em uma única operação e reclassificar ou excluir várias imagens em lote, com confirmação e preservação das cópias já abertas, respeitando os limites de referências abertas e memória da sessão, permite reutilizar ou excluir referências entre sessões e limita a coleção a 64 imagens e 64 milhões de pixels. O índice migra automaticamente dos formatos 1 e 2 para o formato 3 ao salvar alterações, mantendo a leitura de bibliotecas antigas. O formato 3 persiste até 32 categorias personalizadas, cada uma com nome de até 40 caracteres. É possível criar, renomear e excluir categorias em um seletor de gerenciamento separado do controle que atribui a categoria às imagens. Geral é reservada como destino seguro; ao excluir outra categoria, suas imagens são reclassificadas em Geral, sem apagar os arquivos. Os arquivos são armazenados fora dos projetos ArisPaint, com índice JSON atualizado atomicamente. Edição de pontas PNG com corte de margens transparentes, inversão alfa, espelhamento horizontal/vertical e rotação em 90 graus; inversão das máscaras de textura próprias, com os resultados integrados aos parâmetros do pincel e salvos nas predefinições. Imagem de referência flutuante, importação de pontas/texturas próprias para pincéis e biblioteca local de materiais (retículas, padrões, linhas de velocidade e foco, e padrões importados) com preenchimento da seleção.

**Planejado:** organização dos materiais em categorias, guias de estudo e importação organizada de imagens de referência 2D.

## 8. Quadrinhos, páginas e lettering

**Já existe:** divisão da página em quadros (linhas e colunas) como camada com contorno, retícula de pontos como filtro, e balões de fala e caixas de narração com texto ajustado automaticamente.

**Já existe:** projetos com várias páginas (até 200), com gerenciador de miniaturas, criar, duplicar, excluir, reordenar, navegar por PageUp/PageDown e exportar todas em PNG; salvos no `.aris` versão 18. O histórico de desfazer é da página aberta e recomeça ao trocar de página.

**Planejado:** quadros de formato livre, fontes e estilos de texto, modelos de página, páginas duplas e tiras verticais com pré-visualização.

## 9. Animação e gravação

**Já existe (speedpaint):** gravação contínua com marcação temporal, reprodução e pausa, reinício, repetição, navegação quadro a quadro, busca pela linha do tempo e velocidades de 0,5× a 64×. O reprodutor mostra o tempo decorrido e a duração total. É possível salvar o quadro selecionado em PNG, recuperar uma cópia editável do projeto `.aris` no estado salvo mais próximo daquele instante e exportar o processo completo em `.speedpaint` para reabrir e reproduzir depois.

**Já existe (publicação do speedpaint):** exportação em GIF e vídeo AVI (Motion JPEG). A exportação MP4/MOV usa FFmpeg quando disponível e oferece ajustes de duração, taxa de quadros, resolução, qualidade e música de fundo.

**Já existe (speedpaint):** marcadores na linha do tempo identificam os quadros em que há estados editáveis preservados; ao passar o cursor pela linha, uma miniatura mostra o conteúdo e o tempo do quadro correspondente. A prévia usa cache limitado para evitar decodificações repetidas, e o campo numérico permite saltar diretamente para qualquer quadro, inclusive em gravações longas. A compactação também preserva os quadros visuais que servem de referência aos estados editáveis, mantendo seus marcadores alinhados ao instante correto após a redução das capturas periódicas. Quando os estados protegidos tornam a primeira amostragem incapaz de reduzir a gravação, a compactação passa a reduzir apenas os quadros sem snapshot e mantém as extremidades da sessão. Os quadros referenciados por capítulos nomeados também são protegidos, preservando a posição dos marcadores na linha do tempo. O zoom de 100%, 50%, 25%, 10% e 5% trabalha com deslocamento horizontal, sem perder a numeração absoluta. Botões e atalhos permitem saltar entre estados editáveis preservados. Capítulos nomeados pelo usuário aparecem como marcadores distintos, exibem o nome na prévia ao passar o cursor e podem ser criados, renomeados, removidos ou usados para navegar diretamente. Cada capítulo pode ter uma cor própria, escolhida pelo seletor de cores. Os capítulos podem ser agrupados por nome, reorganizados entre grupos e exibidos em submenus próprios. Cada capítulo mantém sua cor e posição ao mudar de grupo. Grupos nomeados possuem controles recolhíveis acima da linha do tempo: ao recolher um grupo, seus capítulos são representados por um único marcador agregado com a quantidade de itens; ao expandir, todos os marcadores individuais voltam a aparecer. A operação altera somente a visualização da gravação e não remove nem modifica capítulos; todos continuam disponíveis no menu de capítulos. Os grupos e atalhos dos capítulos são gravados no arquivo `.speedpaint` versão 8. A versão 8 também verifica com SHA-256 os dados de cada quadro e snapshot editável, incluindo seus timestamps, para detectar corrupção silenciosa; versões 1 a 7 continuam sendo aceitas, sem exigir hashes nos arquivos antigos. Botões de capítulo anterior e próximo navegam em ordem cronológica e são desativados automaticamente nos limites da gravação. Ctrl+Alt+←/→ percorrem os mesmos capítulos pelo teclado; essas combinações ficam reservadas e não podem ser atribuídas a capítulos individuais. Ao passar o cursor sobre um marcador, a prévia mostra também o atalho configurado para aquele capítulo.

**Já existe (speedpaint):** cada capítulo aceita uma combinação configurável de teclas com Ctrl ou Alt. Os atalhos são persistidos no arquivo `.speedpaint` versão 8, têm conflito verificado com os comandos existentes e navegam diretamente para o capítulo durante a reprodução. A integridade dos quadros e dos estados editáveis é verificada ao reabrir a gravação.

**Planejado (speedpaint):** personalização avançada dos comandos e opções de organização da linha do tempo.

**Planejado (animação quadro a quadro):** personalização visual completa do papel de seda, navegação temporal mais precisa, edição de clipes e faixas de áudio na linha do tempo e melhorias de desempenho para documentos com muitos quadros.

## 10. Arquivos, cor e publicação

**Já existe:** projeto nativo ArisPaint, abertura de imagens e exportação achatada em formatos comuns.

**Já existe:** importação e exportação de PSD de 8 bits (RGB; leitura também em tons de cinza) com camadas, pastas de um nível, máscaras, recorte, opacidade, visibilidade e modos de mesclagem. Ajustes não destrutivos por camada são aplicados aos pixels exportados. Ajustes de equilíbrio de cores por camada são aplicados aos pixels exportados. Quando há bases de recorte independentes não representáveis, camadas de ajuste independentes ou efeitos não representáveis, a composição é exportada achatada para preservar a aparência; os parâmetros desses recursos não são mantidos no PSD.

**Planejado:** PSD de 16 bits e compressão ZIP, TIFF, PDF, exportação de páginas e animações, perfis ICC, espaços de cor adicionais, prova de impressão e opções de resolução/DPI.

## 11. Experiência de uso e confiabilidade

**Já existe:** ações automáticas gravadas pelo menu: criar, duplicar, excluir e mesclar camadas, modo, opacidade, recorte, bloqueio de transparência e filtros com os parâmetros usados. A repetição é uma única etapa de desfazer e as ações ficam salvas entre sessões. Curvas, balanço de cores, efeitos e desenho ainda não são gravados.

**Já existe:** padrão único para as janelas (`src/ui/UiKit`): botões, destaque da ação principal, espaçamento e valores dos controles. Janelas novas devem usar `QDialog`, `QFormLayout` e `QDialogButtonBox` para herdar o padrão.

**Já existe:** atalhos, painéis, tema, salvamento de projeto, limites de memória, desfazer/refazer e testes para núcleo e interface.

**Já existe:** cópia de recuperação automática a cada minuto.

**Já existe:** etiquetas de cor por camada, configuráveis pelo menu de contexto, visíveis nas miniaturas e preservadas no projeto .aris versão 6; alterações fazem parte do histórico e podem ser desfeitas/refeitas.

**Já existe:** painel Histórico acoplável com a lista de operações do documento. Selecionar uma etapa navega diretamente para aquele estado usando a mesma pilha de desfazer/refazer, sem criar um sistema paralelo de histórico.

**Planejado:** restauração de versões, personalização de atalhos, layouts de espaço de trabalho, opções de acessibilidade, desempenho com telas grandes e testes de carga.

## Critério de conclusão

A cobertura será evoluída por etapas pequenas. Cada etapa deve compilar em Linux e Windows, passar nos testes existentes e novos, manter compatibilidade com documentos antigos e não introduzir nomes, marcas, recursos visuais ou textos de terceiros no código ou no produto.
