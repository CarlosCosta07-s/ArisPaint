<div align="center">
  <img src="assets/arispaint-icon.svg" alt="Ícone do ArisPaint" width="132">
  <h1>ArisPaint</h1>
  <p><strong>Versão v0.2.5 · Ciclo de estabilização</strong></p>
  <p><strong>Seu espaço para desenhar, ilustrar e criar.</strong></p>
  <p>Software livre de desenho e ilustração para Windows e Linux, com ferramentas de pintura, edição por camadas, recursos vetoriais e opções para quadrinhos e animação.</p>
  <p>
    <a href="#download"><img alt="Baixar para Windows" src="https://img.shields.io/badge/BAIXAR%20PARA-WINDOWS-5142a8?style=for-the-badge&logo=windows&logoColor=white"></a>
    <a href="#recursos"><img alt="Conheça os recursos" src="https://img.shields.io/badge/CONHE%C3%87A-OS%20RECURSOS-25346e?style=for-the-badge"></a>
    <a href="#atalhos-do-teclado"><img alt="Atalhos do teclado" src="https://img.shields.io/badge/ATALHOS-DO%20TECLADO-318f9b?style=for-the-badge"></a>
  </p>
  <p>
    <img alt="Windows e Linux" src="https://img.shields.io/badge/PLATAFORMAS-Windows%20%7C%20Linux-6b69b5?style=flat-square">
    <img alt="Licença GPL 3.0" src="https://img.shields.io/badge/LICEN%C3%87A-GPL--3.0-5a8f65?style=flat-square">
  </p>
</div>

---

## Conheça o ArisPaint

O ArisPaint reúne em um só ambiente as ferramentas essenciais para pintura digital e ilustração, com controles para quem usa mouse ou mesa digitalizadora. A interface oferece espaços de trabalho para diferentes atividades e painéis que podem ser abertos conforme a necessidade.

<div align="center">
  <img src="docs/tela.png" alt="Interface do ArisPaint" width="920">
  <sub>Área de desenho e ferramentas do ArisPaint.</sub>
</div>

## Recursos

| Área | O que você encontra |
|---|---|
| **Biblioteca** | Galeria local com miniaturas geradas em segundo plano e cache por projeto, pastas, pesquisa, favoritos, projetos recentes e ordenação lembrada entre sessões. As miniaturas são atualizadas quando o arquivo muda. A criação de telas mostra uma prévia proporcional antes de abrir o editor. |
| **Atualizações** | Verificação automática de novas releases ao iniciar e a cada seis horas durante o uso. O aplicativo identifica a versão mais recente, mostra as notas e oferece baixar e instalar o pacote compatível, sem precisar visitar o repositório. O arquivo é conferido por tamanho e SHA-256 antes da instalação. |
| **Pintura digital** | Pincel, lápis, borracha, balde, conta-gotas, pontas personalizadas, texturas, estabilizador configurável, previsão visual opcional do próximo trecho e correção inteligente de linhas, retângulos e elipses. |
| **Caneta digitalizadora** | Sensibilidade à pressão e inclinação, curvas de resposta e ajustes de tamanho, opacidade e dureza. |
| **Cores e acabamento** | Paletas organizáveis, harmonias, histórico persistente de até 100 cores, conta-gotas com amostragem configurável, seletor HSV com transparência, degradês lineares e radiais, preenchimento por cor e ajustes de matiz, saturação e luminosidade. Biblioteca com 86 predefinições de filtros, prévia, busca e favoritos. |
| **Precisão e formas** | Linhas e formas geométricas, curvas Bézier, réguas de desenho, guias com encaixe, grade, simetria horizontal e vertical, repetição radial/rotacional ajustável e transformação com alças. |
| **Camadas** | Grupos, máscaras, modos de mesclagem, bloqueios, efeitos e ajustes não destrutivos. |
| **Roda rápida** | Acesso por tecla pressionada, com até seis posições personalizáveis ou seleção automática das ferramentas mais usadas em cada ilustração. |
| **Vetor** | Traços com largura variável pela pressão, formas fechadas editáveis por nós e preenchimento configurável. |
| **Quadrinhos** | Quadros de página e balões de fala com diferentes formatos. |
| **Speedpaint** | Gravação automática e independente da animação quadro a quadro. Registra visualmente a evolução dos traços e mantém etapas concluídas como estados editáveis; permite reprodução acelerada, navegação pelo processo, exportação e reabertura de arquivos de processo <code>.speedpaint</code> e geração de vídeos AVI, MP4 ou MOV. MP4/MOV aceitam música de fundo com volume ajustável; o vídeo exportado pode ser compartilhado como arquivo comum. |
| **Animação** | Linha do tempo, papel de seda, reprodução e exportação de animações. |

## Arquivos e formatos

O ArisPaint trabalha com projetos próprios <code>.aris</code>, abre e exporta arquivos PSD de 8 bits e permite exportar imagens em PNG, animações em GIF e vídeos em AVI, MP4 e MOV. Também oferece exportação de sequências PNG.

As gravações de speedpaint são armazenadas em um arquivo auxiliar <code>.aris.speedpaint</code> ao lado do projeto. Na biblioteca, abra a visualização ampliada de um desenho para reproduzir o time-lapse ou salvar um vídeo. Nas gravações feitas a partir desta versão, o reprodutor também oferece **Salvar arte neste ponto…**: ele recupera o último estado editável registrado até o quadro selecionado e salva uma nova cópia <code>.aris</code>, preservando camadas e páginas. Os estados são capturados ao concluir operações de edição e mantidos dentro de um limite de armazenamento; ao selecionar um ponto no meio de um traço ainda não concluído, a cópia corresponde à última operação concluída antes daquele instante. Gravações antigas continuam reproduzindo e exportando normalmente, mas não contêm esses estados editáveis. A exportação no editor e na biblioteca usa a mesma janela de configurações: duração de 5 a 600 segundos, 24/30/60 FPS, resolução original ou redução para 960, 720 ou 480 px no lado maior, além de três níveis de qualidade. A janela de exportação também permite visualizar amostras reais do início, meio e final da gravação, além de resumir a duração, a quantidade estimada de quadros, a resolução e a qualidade escolhidas. Durante a exportação, uma barra de progresso acompanha a preparação, a codificação e a gravação do arquivo; a operação pode ser cancelada sem manter um vídeo incompleto. A proporção da arte é preservada e os tempos de cada etapa são respeitados na reprodução e na exportação, mesmo quando a amostragem é reduzida para economizar memória. O tempo contabilizado acompanha os gestos de desenho, sem transformar pausas entre eles em quadros de espera. No reprodutor, também é possível salvar como PNG o quadro atualmente selecionado, recuperando uma etapa intermediária do processo. A gravação registra os traços enquanto estão sendo feitos e acompanha o projeto quando ele é renomeado pela biblioteca. A reprodução pode ser configurada para repetir continuamente. Para gravações longas, o armazenamento de quadros reduz gradualmente a frequência de amostragem quando necessário, mantendo o início e o estado mais recente do processo dentro do orçamento de memória. AVI é gerado pelo próprio ArisPaint. MP4 e MOV usam codificação H.264 por meio do FFmpeg e exigem uma instalação com o codificador <code>libx264</code>. O programa verifica essa capacidade antes de mostrar esses formatos. Nesta versão, o FFmpeg não é incluído nos instaladores oficiais; quando ele não está disponível ou não oferece <code>libx264</code>, AVI continua disponível.

## Download

<div align="center">
  <a href="https://github.com/CarlosCosta07-s/ArisPaint/releases">
    <img alt="Baixar ArisPaint" src="https://img.shields.io/badge/BAIXAR-ARISPAINT-5142a8?style=for-the-badge&logo=github&logoColor=white">
  </a>
</div>

Os pacotes oficiais para Windows e Linux ficam na [página de versões do ArisPaint](https://github.com/CarlosCosta07-s/ArisPaint/releases). Ao iniciar, o ArisPaint verifica se existe uma release estável mais recente; durante uma sessão aberta, repete a verificação a cada seis horas. Quando encontra uma versão compatível, mostra as notas da release e pergunta se deseja atualizar. O download ocorre dentro do aplicativo e só é instalado depois de conferir o tamanho e o SHA-256 fornecidos pela API do GitHub. O fechamento do editor respeita a confirmação de salvar ou descartar alterações. Projetos, biblioteca e preferências ficam fora do pacote substituído e são preservados.

A versão estável mais recente é a **v0.2.5**, publicada para Windows e Linux x86_64. Consulte as notas e os pacotes disponíveis na [página de releases](https://github.com/CarlosCosta07-s/ArisPaint/releases/tag/v0.2.5).

**Windows**

- **ArisPaint-Setup.exe** — instalador por usuário, sem exigir permissões de administrador.
- **ArisPaint-Portable.zip** — versão portátil; extraia o conteúdo e execute <code>ArisPaint.exe</code>. O atualizador substitui os arquivos do pacote portátil quando a pasta permite gravação.

**Linux (x86_64)**

- **ArisPaint-0.2.5-Linux-x86_64.tar.gz** — pacote oficial da versão estável atual para Ubuntu 24.04 ou distribuição compatível. Requer as bibliotecas de execução Qt 6 e OpenGL. No Ubuntu 24.04, instale-as com <code>sudo apt install libqt6widgets6t64 libqt6gui6t64 libqt6core6t64 qt6-qpa-plugins libgl1 libxcb-cursor0</code>, extraia o arquivo e execute <code>./ArisPaint</code>. A instalação automática funciona no pacote oficial extraído, quando a pasta permite gravação; instalações em diretórios de sistema devem ser atualizadas manualmente.

## Atalhos da biblioteca

| Atalho | Ação |
|---|---|
| **Ctrl + N** | Criar uma nova ilustração |
| **Ctrl + F** | Focar a busca de projetos |
| **Enter** | Abrir a pasta ou visualizar o projeto selecionado |

## Controles do Speedpaint

| Atalho | Ação |
|---|---|
| **Espaço** | Reproduzir / pausar |
| **Botões “◀ Quadro” / “Quadro ▶”** | Quadro anterior / próximo |
| **← / →** | Quadro anterior / próximo |
| **Home / End** | Primeiro / último quadro |

Os botões de navegação ficam desativados automaticamente nos limites da gravação. Usar um deles durante a reprodução pausa o vídeo antes de selecionar o quadro solicitado.

## Atalhos do teclado

| Atalho | Ação |
|---|---|
| **Q (segurar, padrão)** | Abrir a roda rápida; mova o cursor para escolher e solte para ativar. A tecla pode ser alterada em Configurações. |
| **B / P / E** | Pincel / lápis / borracha |
| **G / I / D** | Balde / conta-gotas / degradê |
| **L / C / R / O** | Linha / curva Bézier / retângulo / elipse |
| **T / V / H** | Texto / mover / mão |
| **Ctrl + Z / Ctrl + Y** | Desfazer / refazer |
| **Ctrl + C / Ctrl + X / Ctrl + V** | Copiar / recortar / colar como camada |
| **[ / ]** | Diminuir / aumentar o tamanho do pincel |
| **X** | Trocar as cores principal e secundária |
| **Ctrl + D** | Cancelar seleção |
| **Delete** | Apagar pixels selecionados |
| **Roda do mouse** | Zoom |
| **Espaço + arrastar** | Mover a visão |
| **Botão direito** | Pegar cor |

## Licença

O ArisPaint é distribuído sob a licença **GNU GPL v3.0**. Consulte o arquivo [LICENSE](LICENSE).

### Pincéis de coleção aberta

Mais de 170 predefinições de pincel vêm de uma coleção liberada em domínio público (CC0 1.0). Só os ajustes numéricos foram convertidos para o motor do ArisPaint (`tools/gen_open_brushes.py`); nenhuma imagem original é distribuída. Os autores estão listados em [docs/BRUSH_CREDITS.md](docs/BRUSH_CREDITS.md).
