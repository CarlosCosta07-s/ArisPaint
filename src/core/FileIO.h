#pragma once

#include <QByteArray>
#include <QString>

class Document;

namespace FileIO {

// Formato nativo .aris: guarda todas as camadas.
bool saveProject(const Document &doc, const QString &path, QString *error);
// O mesmo projeto em memória; "withPages" inclui as demais páginas da obra.
QByteArray projectData(const Document &doc, bool withPages = true, QString *error = nullptr);
bool loadData(Document &doc, const QByteArray &data, QString *error = nullptr);
bool loadProject(Document &doc, const QString &path, QString *error);

// Imagens comuns (PNG, JPEG, BMP). A exportação achata as camadas.
bool importImage(Document &doc, const QString &path, QString *error);
bool exportImage(const Document &doc, const QString &path, QString *error);

}
