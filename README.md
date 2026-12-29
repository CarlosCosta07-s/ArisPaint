<div align="center">
  <img src="assets/arispaint-icon.svg" alt="Ícone do ArisPaint" width="128">
  <h1>ArisPaint</h1>
  <p><strong>Desenhe. Ilustre. Dê vida às suas ideias.</strong></p>
  <p>Um espaço completo para pintura digital e criação visual, com ferramentas de desenho, camadas, recursos vetoriais, quadrinhos e animação.</p>
  <p>
    <a href="#download"><img alt="Baixar ArisPaint" src="https://img.shields.io/badge/BAIXAR-ARISPAINT-5142a8?style=for-the-badge&logo=github&logoColor=white"></a>
    <a href="#recursos"><img alt="Conhecer recursos" src="https://img.shields.io/badge/CONHECER-RECURSOS-25346e?style=for-the-badge"></a>
    <a href="#atalhos-uteis"><img alt="Atalhos" src="https://img.shields.io/badge/ATALHOS-ÚTEIS-318f9b?style=for-the-badge"></a>
    <a href="CHANGELOG.md"><img alt="Histórico de alterações" src="https://img.shields.io/badge/HISTÓRICO-DE%20ALTERAÇÕES-6b69b5?style=for-the-badge"></a>
  </p>
  <p>
    <img alt="Em desenvolvimento 0.3.5" src="https://img.shields.io/badge/EM%20DESENVOLVIMENTO-0.3.5-6b69b5?style=flat-square">
    <img alt="Windows e Linux" src="https://img.shields.io/badge/PLATAFORMAS-Windows%20%7C%20Linux-6b69b5?style=flat-square">
    <img alt="Licença GPL 3.0" src="https://img.shields.io/badge/LICENÇA-GPL--3.0-5a8f65?style=flat-square">
  </p>
</div>

---

## Conheça o ArisPaint

O ArisPaint é um programa de pintura digital e ilustração para Windows e Linux. Ele reúne ferramentas para esboçar, desenhar, colorir, editar composições e criar animações em um único ambiente.

A interface combina uma biblioteca para organizar seus trabalhos com uma área de edição personalizável. Seja usando mouse ou mesa digitalizadora, você pode ajustar as ferramentas e o espaço de trabalho ao seu próprio jeito de criar.

<div align="center">
  <img src="docs/tela.webp" alt="Captura de tela do ArisPaint" width="940">
  <p><sub>Área de trabalho do ArisPaint.</sub></p>
</div>

## Recursos

### Pintura e desenho

- Pincel, lápis, borracha, balde de preenchimento e conta-gotas.
- Pontas de pincel personalizáveis, texturas e estabilizador de traçado configurável.
- Sensibilidade à pressão e à inclinação de canetas digitais, com curvas de resposta ajustáveis.
- Correção de formas e traços, linhas, curvas Bézier, réguas, guias, grade e encaixe.
- Simetria horizontal, vertical, radial e repetição rotacional ajustável.

### Cores e acabamento

- Seletor de cores com transparência, harmonias e paletas organizáveis.
- Histórico de até 100 cores recentes.
- Degradês lineares e radiais e preenchimento por cor.
- Ajustes de matiz, saturação, luminosidade, brilho e contraste.
- Biblioteca com 86 predefinições de filtros, pré-visualização e favoritos.

### Camadas e edição

- Camadas organizadas em grupos e pastas.
- Máscaras raster e de recorte.
- Modos de mesclagem, bloqueios e efeitos não destrutivos.
- Bloqueio de edição individual ou herdado pela pasta, sem impedir ajustes de visibilidade e opacidade.
- Operações em lote para visibilidade, opacidade, modo de mesclagem, recorte, bloqueio de transparência, bloqueio de edição, etiquetas de cor e ativação das máscaras existentes; o painel resume a seleção sem contar duas vezes os membros das pastas, e os bloqueios respeitam a proteção herdada.
- Mover várias camadas e pastas selecionadas uma posição por vez ou diretamente para o topo/base da pilha, mantendo o fundo fixo e uma única etapa de desfazer.
- Transformação, reorganização e histórico para desfazer e refazer alterações.

### Biblioteca de projetos

- Galeria local com miniaturas, pastas, pesquisa e favoritos.
- Acesso a projetos recentes e opções de ordenação.
- Pré-visualização das dimensões ao criar uma nova ilustração.
- Organização dos trabalhos sem depender de uma conta ou serviço online.

### Recursos criativos

- **Roda rápida:** mantenha a tecla configurada pressionada para acessar até seis ferramentas. Você pode escolher as ferramentas ou deixar o ArisPaint selecionar as mais usadas na ilustração atual.
- **Vetor:** formas editáveis por nós e traços com largura variável pela pressão.
- **Quadrinhos:** criação de quadros e balões de fala.
- **Animação:** linha do tempo, papel de seda, reprodução e exportação quadro a quadro. É possível saltar diretamente para um quadro pelo número, com sincronização entre o campo de navegação, a seleção da linha do tempo e a reprodução. Vários quadros selecionados também podem ser movidos juntos para a esquerda ou direita, preservando a ordem e usando uma única operação de desfazer/refazer. A movimentação respeita os limites da animação e nunca aplica apenas parte de uma seleção. Também é possível selecionar vários quadros com Ctrl ou Shift e ajustar suas durações em lote, com uma única operação de desfazer/refazer. As faixas de áudio aceitam vários clipes, com duração WAV detectada diretamente pelos metadados e duração dos demais formatos consultada pelo Qt Multimedia; a forma de onda é gerada pelo FFmpeg quando disponível. Também há zoom e rolagem temporal, encaixe magnético, altura ajustável, volume e mute por faixa e por clipe, fades e volume geral. Clipes podem ser movidos, recortados, duplicados e ter o arquivo de origem substituído preservando os ajustes. Para vídeos MP4/WebM, aceita até oito faixas de áudio com posição, recorte visual por arraste, volume e fades próprios (FFmpeg necessário).
- **Imagem de referência:** painel flutuante com várias imagens, navegação entre referências, ajuste individual de posição, escala e opacidade, espelhamento, restauração de transformação, captura de cores, prévia da tela inteira e biblioteca local persistente para reutilizar imagens entre sessões. A biblioteca permite selecionar várias imagens salvas e adicioná-las ao painel em uma única operação, respeitando os limites de quantidade e memória.
- **Speedpaint:** gravação automática do processo de criação, reprodução acelerada, navegação pelas etapas e exportação de vídeos. Capítulos nomeados podem receber cores próprias, ser organizados em grupos, movidos entre grupos, renomeados em lote ou desagrupados sem perder seus pontos na gravação. Os grupos podem ser recolhidos e expandidos na própria linha do tempo, com marcadores agregados sem ocultar os capítulos do menu. Cada capítulo também aceita um atalho de teclado configurável, salvo na gravação e protegido contra conflitos com os comandos de reprodução. Botões e atalhos Ctrl+Alt+←/→ permitem percorrer os capítulos em ordem sem abrir o menu. A prévia ao passar o cursor sobre um marcador também mostra o atalho atribuído ao capítulo. O quadro final de cada operação concluída é priorizado, inclusive em traços rápidos; capturas intermediárias são compactadas para controlar o uso de memória. Também é possível salvar uma etapa como uma nova ilustração editável.

## Arquivos e formatos

| Tipo | Formatos |
|---|---|
| Projeto editável | `.aris` |
| Processo de Speedpaint | `.aris.speedpaint` |
| Importação | PSD de 8 bits |
| Imagens | PNG e SVG (somente o conteúdo vetorial) |
| Animações | GIF e sequências PNG |
| Vídeos | AVI, MP4 e MOV |

Os arquivos de Speedpaint acompanham o projeto e permitem rever a evolução do desenho. Nas gravações compatíveis, você também pode selecionar uma etapa e salvá-la como uma nova cópia editável, preservando a composição e as camadas. Os arquivos de processo verificam a integridade dos quadros e dos estados editáveis por SHA-256 durante a leitura, para detectar dados corrompidos antes de iniciar a reprodução.

A exportação em MP4 e MOV utiliza FFmpeg com o codificador `libx264`, que precisa estar disponível no sistema. O FFmpeg não está incluído nos instaladores oficiais. A exportação AVI continua disponível sem essa dependência.

<a id="download"></a>

## Download

**Versão estável atual: v0.2.5**

Escolha o pacote correspondente ao seu sistema:

| Sistema | Pacote | Download |
|---|---|---|
| Windows | Instalador por usuário | [ArisPaint-Setup.exe](https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Setup.exe) |
| Windows | Versão portátil | [ArisPaint-Portable.zip](https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Portable.zip) |
| Linux x86_64 | Pacote para Ubuntu 24.04 ou distribuição compatível | [ArisPaint-0.2.5-Linux-x86_64.tar.gz](https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-0.2.5-Linux-x86_64.tar.gz) |

<div align="center">
  <a href="https://github.com/CarlosCosta07-s/ArisPaint/releases/tag/v0.2.5">
    <img alt="Ver versão 0.2.5" src="https://img.shields.io/badge/VER-NOTAS%20DA%20VERSÃO-5142a8?style=for-the-badge">
  </a>
  <a href="https://github.com/CarlosCosta07-s/ArisPaint/releases">
    <img alt="Todas as versões" src="https://img.shields.io/badge/TODAS-AS%20VERSÕES-25346e?style=for-the-badge">
  </a>
</div>

### Instalação no Linux

O pacote Linux é destinado a sistemas x86_64 compatíveis com Ubuntu 24.04. Ele requer as bibliotecas de execução Qt 6, Qt Multimedia e OpenGL. No Ubuntu 24.04, instale as dependências com:

```bash
sudo apt install libqt6widgets6t64 libqt6gui6t64 libqt6core6t64 libqt6multimedia6 qt6-qpa-plugins libgl1 libxcb-cursor0
```

Depois, extraia o pacote e execute `./ArisPaint`.

### Atualizações

O ArisPaint verifica automaticamente se há uma nova versão estável disponível. Quando uma atualização compatível é encontrada, o programa apresenta as informações da versão e permite iniciar o download e a instalação sem precisar procurar o pacote manualmente.

O instalador confere o tamanho e o SHA-256 do arquivo antes de atualizar. Seus projetos, a biblioteca e as preferências ficam preservados. A atualização automática depende de permissão de escrita na pasta do programa; em diretórios protegidos do sistema, pode ser necessário instalar a atualização manualmente.

## Atalhos úteis

| Atalho | Ação |
|---|---|
| **Q** (manter pressionado, padrão) | Abrir a roda rápida de ferramentas |
| **B / P / E** | Pincel / lápis / borracha |
| **G / I / D** | Balde / conta-gotas / degradê |
| **L / C / R / O** | Linha / curva Bézier / retângulo / elipse |
| **Ctrl + Z / Ctrl + Y** | Desfazer / refazer |
| **[ / ]** | Diminuir / aumentar o tamanho do pincel |
| **Roda do mouse** | Aproximar / afastar a tela |
| **Espaço + arrastar** | Mover a área de desenho |

A tecla da roda rápida pode ser alterada nas configurações. Os atalhos completos e suas configurações ficam disponíveis no próprio aplicativo.

## Licença

O ArisPaint é distribuído sob a licença **GNU General Public License v3.0**. Consulte o arquivo [LICENSE](LICENSE).

Mais de 170 predefinições de pincel utilizam configurações derivadas de uma coleção em domínio público (CC0 1.0). Os créditos estão disponíveis em [docs/BRUSH_CREDITS.md](docs/BRUSH_CREDITS.md).
