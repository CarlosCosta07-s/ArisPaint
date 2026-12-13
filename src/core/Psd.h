#pragma once

#include <QString>

class Document;

// Leitura e gravação de arquivos PSD (8 bits, RGB ou tons de cinza).
// Guarda camadas, pastas, máscaras, opacidade, visibilidade, recorte e mesclagem.
namespace Psd {

bool save(const Document &doc, const QString &path, QString *error);
// Pastas dentro de pastas viram uma só; ajustes e efeitos não são recriados.
bool load(Document &doc, const QString &path, QString *error);

}
