# ArisPaint

**ArisPaint** é um projeto de software livre para desenho digital e ilustração em computadores Windows e Linux. A experiência de uso é inspirada em aplicativos de pintura digital com ferramentas acessíveis, tela central e painéis de camadas, mas a interface e a implementação são próprias.

O projeto está em estágio inicial: esta primeira base entrega um aplicativo desktop C++/Qt executável e estabelece a arquitetura para evoluir o motor de pintura.

## Tecnologias

- **C++20** para o núcleo do aplicativo.
- **Qt 6 Widgets** para a interface desktop.
- **QPainter / QImage** para renderização e edição raster nesta primeira versão.
- **CMake** para configuração e compilação multiplataforma.

## Recursos já implementados

- Janela desktop com barra de menus e ferramentas.
- Tela de desenho com fundo quadriculado para transparência.
- Pincel e borracha com controle de tamanho e opacidade.
- Seletor de cores.
- Camadas raster com criação, remoção e alternância de visibilidade.
- Desfazer e refazer traços.
- Zoom com roda do mouse e movimentação da tela com botão direito ou botão do meio.
- Importação de imagens PNG, JPEG, BMP e WebP.
- Salvamento de projetos .arispaint com camadas separadas.
- Exportação do resultado composto para PNG.

## Requisitos

- CMake 3.21 ou superior.
- Compilador com suporte a C++20.
- Qt 6.4 ou superior, módulo Widgets.

### Windows

Instale o Qt 6 com o componente Qt Widgets e um compilador compatível (MSVC ou MinGW). Configure o CMake apontando para a instalação do Qt, se necessário:

    cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2022_64"
    cmake --build build --config Release

### Ubuntu / Debian

    sudo apt update
    sudo apt install build-essential cmake qt6-base-dev
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel

Execute o aplicativo com:

    ./build/arispaint

## Atalhos e interação

| Ação | Comando |
| --- | --- |
| Novo documento | Ctrl+N |
| Abrir projeto | Ctrl+O |
| Salvar projeto | Ctrl+S |
| Salvar como | Ctrl+Shift+S |
| Desfazer / refazer | Ctrl+Z / Ctrl+Y |
| Zoom | Roda do mouse |
| Mover a tela | Botão direito ou botão do meio + arrastar |
| Desenhar | Botão esquerdo + arrastar |

## Formato de projeto

O arquivo .arispaint é um documento JSON versionado. Cada camada é armazenada como uma imagem PNG codificada em Base64, preservando transparência, nome, visibilidade e opacidade. O formato será evoluído com migrações explícitas de versão.

## Próximas etapas

1. Melhorar o histórico de edição para cobrir operações de camadas e documentos.
2. Implementar seleção de ferramentas, formas, preenchimento e conta-gotas.
3. Adicionar pressão de caneta e suporte a tablets gráficos.
4. Desenvolver pincéis configuráveis, estabilização de traço e atalhos personalizáveis.
5. Evoluir o sistema de camadas com reordenação, máscaras e modos de mesclagem.
6. Criar testes automatizados para o formato de projeto e o motor de pintura.
7. Preparar pacotes de instalação para Windows e Linux.

## Licença

O ArisPaint é distribuído sob a licença MIT. Consulte o arquivo LICENSE.
