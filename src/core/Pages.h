#pragma once

#include <QImage>
#include <QString>

class Document;

// Obra com várias páginas. A página aberta vive no documento; as outras ficam
// compactadas. O histórico de desfazer vale só para a página aberta.
namespace Pages {

constexpr int Max = 200;

bool goTo(Document &doc, int page, QString *error = nullptr);
// Nova página em branco (ou cópia da atual) logo depois da atual, já aberta.
bool add(Document &doc, bool duplicate, QString *error = nullptr);
// Nova página em branco com tamanho próprio (por exemplo, de um manuscrito).
bool addBlank(Document &doc, const QSize &size, QString *error = nullptr);
bool remove(Document &doc, QString *error = nullptr); // apaga a atual; não há desfazer
bool move(Document &doc, int delta);                  // muda a atual de posição
QImage render(const Document &doc, int page);

}
