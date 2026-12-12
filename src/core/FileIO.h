#pragma once

#include <QString>

class Document;

namespace FileIO {

// Formato nativo .aris: guarda todas as camadas.
bool saveProject(const Document &doc, const QString &path, QString *error);
bool loadProject(Document &doc, const QString &path, QString *error);

// Imagens comuns (PNG, JPEG, BMP). A exportação achata as camadas.
bool importImage(Document &doc, const QString &path, QString *error);
bool exportImage(const Document &doc, const QString &path, QString *error);

}
