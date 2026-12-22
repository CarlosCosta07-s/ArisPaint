#pragma once

#include "core/Animation.h"

#include <QString>

namespace AnimationExport {

enum class Format { Gif, Avi, Mp4, WebM, PngSequence };

Format formatForSuffix(const QString &suffix, bool *known = nullptr);
// MP4 e WebM dependem do FFmpeg; o resto funciona sem dependências externas.
bool needsFfmpeg(Format format);
// Argumentos do FFmpeg para juntar a sequência de imagens e as faixas de áudio.
QStringList ffmpegArguments(Format format, const QString &framePattern, int fps,
                            const QVector<AudioTrack> &audio, int durationMs,
                            const QString &output, int masterVolume = 100);
// Grava os quadros (já com as durações aplicadas) no formato pedido.
bool save(const QVector<QImage> &frames, int fps, const QVector<AudioTrack> &audio,
          Format format, const QString &path, QString *error = nullptr,
          int masterVolume = 100);

}
