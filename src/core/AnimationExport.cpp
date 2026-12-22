#include "core/AnimationExport.h"

#include "core/Gif.h"
#include "core/ProcessRecorder.h"
#include "core/AtomicFile.h"

#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryDir>

namespace AnimationExport {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("AnimationExport", text); }

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

QImage flattened(const QImage &frame)
{
    QImage flat(frame.size(), QImage::Format_RGB32);
    flat.fill(Qt::white);
    QPainter(&flat).drawImage(0, 0, frame);
    return flat;
}

}

Format formatForSuffix(const QString &suffix, bool *known)
{
    const QString s = suffix.toLower();
    if (known)
        *known = true;
    if (s == QLatin1String("gif"))
        return Format::Gif;
    if (s == QLatin1String("avi"))
        return Format::Avi;
    if (s == QLatin1String("mp4") || s == QLatin1String("mov"))
        return Format::Mp4;
    if (s == QLatin1String("webm"))
        return Format::WebM;
    if (s == QLatin1String("png"))
        return Format::PngSequence;
    if (known)
        *known = false;
    return Format::Gif;
}

bool needsFfmpeg(Format format)
{
    return format == Format::Mp4 || format == Format::WebM;
}

QStringList ffmpegArguments(Format format, const QString &framePattern, int fps,
                            const QVector<AudioTrack> &audio, int durationMs,
                            const QString &output, int masterVolume)
{
    QStringList args{QStringLiteral("-y"), QStringLiteral("-hide_banner"),
                     QStringLiteral("-loglevel"), QStringLiteral("error"),
                     QStringLiteral("-framerate"), QString::number(fps),
                     QStringLiteral("-i"), framePattern};
    QStringList graph;
    QStringList mixed;
    int input = 1;
    for (const AudioTrack &track : audio) {
        args << QStringLiteral("-i") << track.path;
        QStringList filters;
        QString trim = QStringLiteral("atrim=start=%1")
                           .arg(QString::number(track.trimStartMs / 1000.0, 'f', 3));
        if (track.trimEndMs > 0)
            trim += QStringLiteral(":end=%1")
                        .arg(QString::number(track.trimEndMs / 1000.0, 'f', 3));
        filters << trim << QStringLiteral("asetpts=PTS-STARTPTS");
        const int clipDurationMs = track.trimEndMs > track.trimStartMs
            ? track.trimEndMs - track.trimStartMs
            : qMax(0, durationMs - track.offsetMs);
        const int fadeInMs = qMin(track.fadeInMs, clipDurationMs);
        const int fadeOutMs = qMin(track.fadeOutMs, clipDurationMs);
        if (fadeInMs > 0) {
            filters << QStringLiteral("afade=t=in:st=0:d=%1")
                           .arg(QString::number(fadeInMs / 1000.0, 'f', 3));
        }
        if (fadeOutMs > 0) {
            const int fadeStartMs = qMax(0, clipDurationMs - fadeOutMs);
            filters << QStringLiteral("afade=t=out:st=%1:d=%2")
                           .arg(QString::number(fadeStartMs / 1000.0, 'f', 3),
                                QString::number(fadeOutMs / 1000.0, 'f', 3));
        }
        const int effectiveVolume = (track.muted || track.trackMuted) ? 0
            : (track.volume * track.trackVolume * qBound(0, masterVolume, 200)) / 10000;
        filters << QStringLiteral("volume=%1")
                       .arg(QString::number(effectiveVolume / 100.0, 'f', 2));
        filters << QStringLiteral("adelay=%1:all=1").arg(track.offsetMs);
        graph << QStringLiteral("[%1:a]%2[a%1]")
                     .arg(input).arg(filters.join(QLatin1Char(',')));
        mixed << QStringLiteral("[a%1]").arg(input);
        ++input;
    }
    if (!audio.isEmpty()) {
        graph << QStringLiteral("%1amix=inputs=%2:normalize=0:duration=longest[aout]")
                     .arg(mixed.join(QString())).arg(mixed.size());
        args << QStringLiteral("-filter_complex") << graph.join(QLatin1Char(';'))
             << QStringLiteral("-map") << QStringLiteral("0:v")
             << QStringLiteral("-map") << QStringLiteral("[aout]");
    }
    if (format == Format::WebM) {
        args << QStringLiteral("-c:v") << QStringLiteral("libvpx-vp9")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
             << QStringLiteral("-b:v") << QStringLiteral("0")
             << QStringLiteral("-crf") << QStringLiteral("30");
        if (!audio.isEmpty())
            args << QStringLiteral("-c:a") << QStringLiteral("libopus");
    } else {
        args << QStringLiteral("-c:v") << QStringLiteral("libx264")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
             << QStringLiteral("-crf") << QStringLiteral("18")
             << QStringLiteral("-movflags") << QStringLiteral("+faststart");
        if (!audio.isEmpty())
            args << QStringLiteral("-c:a") << QStringLiteral("aac");
    }
    // O vídeo termina junto com a última imagem, mesmo que o áudio seja maior.
    args << QStringLiteral("-t") << QString::number(durationMs / 1000.0, 'f', 3) << output;
    return args;
}

bool save(const QVector<QImage> &frames, int fps, const QVector<AudioTrack> &audio,
          Format format, const QString &path, QString *error, int masterVolume)
{
    if (frames.isEmpty())
        return fail(error, tr("A animação não tem quadros."));
    switch (format) {
    case Format::Gif:
        return Gif::save(frames, fps, path, error);
    case Format::Avi: {
        ProcessRecorder video(int(frames.size()) + 4);
        for (const QImage &frame : frames)
            video.addFrame(flattened(frame));
        return video.saveAvi(path, fps, error, 0);
    }
    case Format::PngSequence: {
        const QFileInfo info(path);
        QTemporaryDir staging(info.dir().filePath(QStringLiteral(".arisp-frames-XXXXXX")));
        if (!staging.isValid())
            return fail(error, tr("Não foi possível preparar a sequência de imagens."));

        QVector<QString> stagedPaths;
        QVector<QString> destinationPaths;
        stagedPaths.reserve(frames.size());
        destinationPaths.reserve(frames.size());

        // Prepare every frame before touching existing output files. This prevents
        // a failed PNG encode from leaving a partially updated sequence.
        for (int i = 0; i < frames.size(); ++i) {
            const QString name = info.dir().filePath(QStringLiteral("%1_%2.png")
                .arg(info.completeBaseName()).arg(i + 1, 3, 10, QLatin1Char('0')));
            const QString staged = staging.filePath(
                QStringLiteral("frame_%1.png").arg(i + 1, 6, 10, QLatin1Char('0')));
            if (!frames.at(i).save(staged, "PNG"))
                return fail(error, tr("Não foi possível preparar o quadro %1 da sequência.")
                                      .arg(i + 1));
            stagedPaths.append(staged);
            destinationPaths.append(name);
        }

        // Each final image is atomically replaced. A filesystem cannot commit
        // several independent filenames as one indivisible operation.
        for (int i = 0; i < stagedPaths.size(); ++i) {
            QString replaceError;
            if (!AtomicFile::replaceFromFile(stagedPaths.at(i),
                                             destinationPaths.at(i), &replaceError)) {
                return fail(error, tr("Não foi possível gravar %1: %2")
                                      .arg(destinationPaths.at(i), replaceError));
            }
        }

        // A shorter re-export must not leave trailing frames from the previous
        // sequence. Match only files generated by this exact base name and only
        // numeric frame suffixes, leaving unrelated images untouched.
        const QString framePrefix = info.completeBaseName() + QLatin1Char('_');
        const QFileInfoList outputFiles = info.dir().entryInfoList(
            QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
        for (const QFileInfo &file : outputFiles) {
            if (file.isSymLink())
                continue;
            const QString fileName = file.fileName();
            if (!fileName.startsWith(framePrefix) || !fileName.endsWith(QStringLiteral(".png")))
                continue;

            const QString number = fileName.mid(
                framePrefix.size(), fileName.size() - framePrefix.size() - 4);
            if (number.size() < 3)
                continue;
            bool digitsOnly = true;
            for (const QChar digit : number) {
                if (digit < QLatin1Char('0') || digit > QLatin1Char('9')) {
                    digitsOnly = false;
                    break;
                }
            }
            if (!digitsOnly)
                continue;

            bool validNumber = false;
            const int frameNumber = number.toInt(&validNumber);
            if (!validNumber || frameNumber <= frames.size())
                continue;
            if (!QFile::remove(file.absoluteFilePath())) {
                return fail(error, tr("Não foi possível remover o quadro antigo %1.")
                                      .arg(file.fileName()));
            }
        }
        return true;
    }
    case Format::Mp4:
    case Format::WebM:
        break;
    }

    const QString ffmpeg = ProcessRecorder::ffmpegExecutable();
    if (ffmpeg.isEmpty())
        return fail(error, tr("Para exportar em MP4 ou WebM, instale o FFmpeg ou coloque ffmpeg ao lado do ArisPaint. GIF, AVI e PNG funcionam sem ele."));
    QVector<AudioTrack> usable;
    for (const AudioTrack &track : audio) {
        if (!QFileInfo::exists(track.path))
            return fail(error, tr("A faixa de áudio %1 não foi encontrada.").arg(track.path));
        if (track.trimEndMs > 0 && track.trimEndMs <= track.trimStartMs)
            return fail(error, tr("O fim do trecho de áudio deve ser posterior ao início."));
        usable.append(track);
    }
    QTemporaryDir dir;
    if (!dir.isValid())
        return fail(error, tr("Não foi possível criar a pasta temporária para a exportação."));
    for (int i = 0; i < frames.size(); ++i) {
        // Dimensões pares são exigidas pelo H.264 em yuv420p.
        QImage flat = flattened(frames.at(i));
        const QSize even(flat.width() & ~1, flat.height() & ~1);
        if (even.isEmpty())
            return fail(error, tr("A tela é pequena demais para vídeo."));
        if (even != flat.size())
            flat = flat.copy(0, 0, even.width(), even.height());
        if (!flat.save(dir.filePath(QStringLiteral("f%1.png").arg(i + 1, 6, 10, QLatin1Char('0'))), "PNG"))
            return fail(error, tr("Não foi possível gravar os quadros temporários."));
    }
    const int duration = int(qint64(frames.size()) * 1000 / qMax(1, fps));
    // O FFmpeg nunca escreve diretamente no destino escolhido pelo usuário.
    // Uma falha de codificação não pode apagar um arquivo que já existia.
    QString extension = QFileInfo(path).suffix().toLower();
    if (extension.isEmpty())
        extension = format == Format::WebM ? QStringLiteral("webm") : QStringLiteral("mp4");
    const QString encodedPath = dir.filePath(QStringLiteral("animation.") + extension);
    QProcess process;
    process.setProgram(ffmpeg);
    process.setArguments(ffmpegArguments(format, dir.filePath(QStringLiteral("f%06d.png")), fps,
                                         usable, duration, encodedPath, masterVolume));
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start();
    if (!process.waitForStarted(5000))
        return fail(error, tr("Não foi possível iniciar o FFmpeg."));
    if (!process.waitForFinished(10 * 60 * 1000)) {
        process.kill();
        process.waitForFinished();
        return fail(error, tr("O FFmpeg demorou demais e foi interrompido."));
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return fail(error, tr("O FFmpeg não conseguiu criar o vídeo: %1")
                               .arg(QString::fromLocal8Bit(process.readAll()).trimmed().right(300)));
    }

    QFile encodedFile(encodedPath);
    if (!encodedFile.open(QIODevice::ReadOnly) || encodedFile.size() <= 0)
        return fail(error, tr("O FFmpeg terminou sem produzir um arquivo de vídeo válido."));

    // QSaveFile grava ao lado do destino e só substitui o arquivo anterior
    // depois que todo o vídeo foi copiado com sucesso.
    QSaveFile destination(path);
    if (!destination.open(QIODevice::WriteOnly))
        return fail(error, destination.errorString());

    qint64 copiedBytes = 0;
    const qint64 encodedSize = encodedFile.size();
    while (!encodedFile.atEnd()) {
        const QByteArray chunk = encodedFile.read(1024 * 1024);
        if (chunk.isEmpty()) {
            destination.cancelWriting();
            const QString reason = encodedFile.error() == QFile::NoError
                ? tr("O arquivo temporário de vídeo terminou antes do esperado.")
                : encodedFile.errorString();
            return fail(error, reason);
        }

        qint64 offset = 0;
        while (offset < chunk.size()) {
            const qint64 written = destination.write(
                chunk.constData() + offset, chunk.size() - offset);
            if (written <= 0) {
                destination.cancelWriting();
                return fail(error, destination.errorString());
            }
            offset += written;
        }
        copiedBytes += chunk.size();
    }

    if (copiedBytes != encodedSize) {
        destination.cancelWriting();
        return fail(error, tr("O vídeo temporário foi copiado de forma incompleta."));
    }
    if (!destination.commit())
        return fail(error, destination.errorString());
    return true;
}

}
