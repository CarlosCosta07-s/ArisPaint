#pragma once

#include <QString>

class Document;

// Leitura e gravação de arquivos PSD (8 bits, RGB ou tons de cinza).
// Com camadas de ajuste independentes ou efeitos de camada, exporta uma composição achatada para preservar a aparência.
namespace Psd {

bool save(const Document &doc, const QString &path, QString *error);
// Ajustes de cor são aplicados aos pixels das camadas exportadas; os parâmetros não são preservados.
bool load(Document &doc, const QString &path, QString *error);

}
