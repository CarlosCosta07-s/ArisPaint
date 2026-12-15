#pragma once

class Document;
class QWidget;

namespace TileUi {

// Desloca a camada ativa com repetição das bordas (para criar texturas sem emenda).
bool offsetActiveLayer(QWidget *parent, Document &doc);
// Mostra a imagem final repetida em grade para conferir a emenda.
void previewRepeat(QWidget *parent, Document &doc);

}
