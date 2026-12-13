#pragma once

class QApplication;
class QDialogButtonBox;
class QWidget;

// Padrão visual comum a todas as janelas e painéis.
namespace UiKit {

// Estilo, cores e regras das janelas. Chamado uma vez, na abertura do programa.
void apply(QApplication &app);

// Mostra o valor ao lado de cada controle deslizante que esteja em um formulário.
// Propriedades opcionais do controle: "suffix" (texto) e "decimals" (casas).
void addSliderValues(QWidget *root);

// Botões em português, com a ação principal em destaque.
void standardizeButtons(QDialogButtonBox *box);

}
