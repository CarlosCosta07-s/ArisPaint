#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>

// Retorna a média RGB ponderada pela cobertura alfa da região quadrada centrada no ponto.
// Uma imagem/região sem pixels visíveis ou um ponto fora da imagem resulta em QColor inválida.
QColor sampleAverageColor(const QImage &image, const QPoint &center, int sampleSize);
