#pragma once

#include <QImage>
#include <QString>
#include <QVector>

namespace Gif {

// GIF animado, em repetição. Transparência vira branco e cada quadro usa sua
// própria paleta de até 256 cores.
bool save(const QVector<QImage> &frames, int fps, const QString &path, QString *error = nullptr);

}
