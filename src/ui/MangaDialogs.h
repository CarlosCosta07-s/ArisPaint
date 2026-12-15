#pragma once

#include <QString>

class Document;
class QWidget;

// Janelas das ferramentas de mangá e quadrinhos. Cada função mostra a janela,
// aplica o resultado ao documento e diz se algo mudou.
namespace MangaUi {

// Cria uma página nova com o tamanho do manuscrito, guias e quadros.
bool newManuscript(QWidget *parent, Document &doc);
// Camada de retícula (pontos, linhas ou grade).
bool addTone(QWidget *parent, Document &doc);
// Camada de linhas de movimento ou de concentração.
bool addSpeedLines(QWidget *parent, Document &doc);
// Divide os quadros da camada ativa com um corte reto ou inclinado.
bool dividePanels(QWidget *parent, Document &doc);

}
