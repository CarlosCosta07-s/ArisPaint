#pragma once

#include <QString>

#include "core/Manga.h"

class Document;
class QWidget;

// Janelas das ferramentas de mangá e quadrinhos. Cada função mostra a janela,
// aplica o resultado ao documento e diz se algo mudou.
namespace MangaUi {

// Cria uma página nova com o tamanho do manuscrito, guias e quadros.
bool newManuscript(QWidget *parent, Document &doc);
// Monta quadros e guias de um manuscrito na página aberta (que já tem o tamanho certo).
void populateManuscript(QWidget *parent, Document &doc, const Manga::Manuscript &m, int rows,
                        int columns, bool guides);
// Camada de retícula (pontos, linhas ou grade).
bool addTone(QWidget *parent, Document &doc);
// Camada de linhas de movimento ou de concentração.
bool addSpeedLines(QWidget *parent, Document &doc);
// Divide os quadros da camada ativa com um corte reto ou inclinado.
bool dividePanels(QWidget *parent, Document &doc);

}
