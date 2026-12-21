#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

class Document;

// Exportação do conteúdo vetorial para SVG. Só as camadas vetoriais visíveis entram;
// o restante da composição (pixels, efeitos, máscaras, recortes) não é representável
// e é listado em "notes" para que a interface avise a pessoa.
namespace SvgExport {

struct Result {
    QByteArray svg;
    int layers = 0;  // camadas vetoriais exportadas
    int strokes = 0; // traços exportados
    QStringList notes;
};

// Falha se o documento não tem nenhuma camada vetorial visível com traços.
bool build(const Document &doc, Result *result, QString *error = nullptr);
// Grava o SVG sem substituir o arquivo existente por uma saída incompleta.
bool save(const Document &doc, const QString &path, QString *error = nullptr,
          QStringList *notes = nullptr);

}
