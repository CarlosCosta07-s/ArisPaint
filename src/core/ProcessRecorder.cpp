#include "core/ProcessRecorder.h"

#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QPainter>
#include <QSaveFile>
#include <QImageReader>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace {
constexpr quint32 ArchiveMagic = 0x53504452; // "SPDR"
constexpr quint32 ArchiveVersion = 1;
constexpr qint64 MaxArchiveBytes = 256LL * 1024 * 1024;
constexpr int MaxFrameBytes = 8 * 1024 * 1024;

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}
}

void ProcessRecorder::addFrame(const QImage &image)
{
    if (image.isNull())
        return;
    if (!m_frames.isEmpty() && ++m_skipped < m_stride)
        return;
    m_skipped = 0;

    if (m_frames.isEmpty()) {
        QSize size = image.size();
        if (size.width() > MaxSide || size.height() > MaxSide)
            size.scale(MaxSide, MaxSide, Qt::KeepAspectRatio);
        // Muitos reprodutores exigem dimensões pares.
        m_size = QSize(qMax(2, size.width() & ~1), qMax(2, size.height() & ~1));
    }

    QImage frame(m_size, QImage::Format_RGB32);
    frame.fill(Qt::white);
    const QImage scaled = image.scaled(m_size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter p(&frame);
    p.drawImage((m_size.width() - scaled.width()) / 2, (m_size.height() - scaled.height()) / 2, scaled);
    p.end();

    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    if (!frame.save(&buffer, "JPG", 88))
        return;
    // Evita quadros repetidos durante pausas curtas ou movimentos sem alteração visual.
    if (!m_frames.isEmpty() && m_frames.constLast() == jpeg)
        return;
    m_frames.append(jpeg);

    if (m_frames.size() >= m_maxFrames) {
        QVector<QByteArray> kept;
        kept.reserve(m_frames.size() / 2 + 1);
        for (int i = 0; i < m_frames.size(); i += 2)
            kept.append(m_frames.at(i));
        // O quadro mais recente é sempre preservado.
        if (m_frames.size() % 2 == 0)
            kept.append(m_frames.last());
        m_frames = kept;
        m_stride *= 2;
    }
}

void ProcessRecorder::clear()
{
    m_frames.clear();
    m_size = QSize();
    m_stride = 1;
    m_skipped = 0;
}

QImage ProcessRecorder::frameAt(int index) const
{
    if (index < 0 || index >= m_frames.size())
        return {};
    return QImage::fromData(m_frames.at(index), "JPG");
}

bool ProcessRecorder::saveArchive(const QString &path, QString *error) const
{
    if (m_frames.isEmpty())
        return fail(error, tr("Não há quadros de speedpaint para salvar."));

    qint64 payloadSize = 0;
    for (const QByteArray &frame : m_frames) {
        if (frame.isEmpty() || frame.size() > MaxFrameBytes)
            return fail(error, tr("A gravação contém um quadro inválido."));
        payloadSize += frame.size() + 4;
        if (payloadSize > MaxArchiveBytes - 20)
            return fail(error, tr("A gravação excede o limite de 256 MiB."));
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, file.errorString());

    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_4);
    out << ArchiveMagic << ArchiveVersion << m_size << qint32(m_frames.size());
    for (const QByteArray &frame : m_frames)
        out << frame;

    if (out.status() != QDataStream::Ok || !file.commit())
        return fail(error, file.errorString());
    return true;
}

bool ProcessRecorder::loadArchive(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());
    if (file.size() < 20 || file.size() > MaxArchiveBytes)
        return fail(error, tr("O arquivo de speedpaint tem um tamanho inválido."));

    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_4);
    quint32 magic = 0;
    quint32 version = 0;
    QSize size;
    qint32 count = 0;
    in >> magic >> version >> size >> count;

    if (in.status() != QDataStream::Ok || magic != ArchiveMagic
        || version != ArchiveVersion || size.width() < 2 || size.height() < 2
        || size.width() > MaxSide || size.height() > MaxSide
        || count < 1 || count > m_maxFrames)
        return fail(error, tr("O arquivo de speedpaint não é válido ou é incompatível."));

    QVector<QByteArray> frames;
    frames.reserve(count);
    qint64 totalBytes = 0;
    for (int i = 0; i < count; ++i) {
        QByteArray jpeg;
        in >> jpeg;
        if (in.status() != QDataStream::Ok || jpeg.isEmpty()
            || jpeg.size() > MaxFrameBytes)
            return fail(error, tr("O arquivo de speedpaint contém um quadro inválido."));

        totalBytes += jpeg.size();
        if (totalBytes > MaxArchiveBytes)
            return fail(error, tr("A gravação excede o limite de 256 MiB."));

        QBuffer frameBuffer(&jpeg);
        frameBuffer.open(QIODevice::ReadOnly);
        QImageReader reader(&frameBuffer, "JPG");
        const QSize decodedSize = reader.size();
        if (!decodedSize.isValid() || decodedSize != size
            || decodedSize.width() > MaxSide || decodedSize.height() > MaxSide)
            return fail(error, tr("Um quadro do speedpaint tem dimensões inválidas."));
        const QImage decoded = reader.read();
        if (decoded.isNull())
            return fail(error, tr("Não foi possível decodificar um quadro do speedpaint."));
        frames.append(jpeg);
    }

    if (in.status() != QDataStream::Ok || !file.atEnd())
        return fail(error, tr("O arquivo de speedpaint está incompleto ou contém dados extras."));

    m_frames = frames;
    m_size = size;
    m_stride = 1;
    m_skipped = 0;
    return true;
}

bool ProcessRecorder::saveAvi(const QString &path, int fps, QString *error,
                                int holdSeconds, int targetDurationSeconds) const
{
    auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return false;
    };
    if (m_frames.isEmpty())
        return fail(tr("Nada foi gravado ainda."));
    fps = qBound(1, fps, 60);

    // Com duração definida, distribui os quadros de toda a gravação ao longo
    // do vídeo, em vez de simplesmente acelerar a taxa de reprodução.
    QVector<int> order;
    if (targetDurationSeconds > 0) {
        const int duration = qBound(1, targetDurationSeconds, 600);
        const int outputFrames = fps * duration;
        order.reserve(outputFrames);
        for (int i = 0; i < outputFrames; ++i) {
            const qreal progress = outputFrames > 1
                ? qreal(i) / qreal(outputFrames - 1) : 0.0;
            const int sourceIndex = qRound(progress * qreal(m_frames.size() - 1));
            order.append(qBound(0, sourceIndex, m_frames.size() - 1));
        }
    } else {
        // Sequência padrão: os quadros gravados e o último repetido no final.
        for (int i = 0; i < m_frames.size(); ++i)
            order.append(i);
        for (int i = 0; i < fps * qBound(0, holdSeconds, 10); ++i)
            order.append(m_frames.size() - 1);
    }

    quint32 largest = 0;
    qint64 movieSize = 4; // "movi"
    for (int index : order) {
        const quint32 size = m_frames.at(index).size();
        largest = qMax(largest, size);
        movieSize += 8 + size + (size & 1);
    }
    const quint32 count = order.size();
    constexpr quint32 HeaderList = 192;
    const qint64 riffSize = 4 + (8 + HeaderList) + (8 + movieSize) + (8 + 16 * qint64(count));
    if (riffSize > 0x7fffffff)
        return fail(tr("O vídeo ficaria grande demais (mais de 2 GB)."));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(file.errorString());
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    auto tag = [&out](const char *name) { out.writeRawData(name, 4); };
    const quint32 width = m_size.width();
    const quint32 height = m_size.height();

    tag("RIFF"); out << quint32(riffSize); tag("AVI ");

    tag("LIST"); out << HeaderList; tag("hdrl");
    tag("avih"); out << quint32(56)
        << quint32(1000000 / fps) << quint32(largest * fps) << quint32(0)
        << quint32(0x10) // possui índice
        << count << quint32(0) << quint32(1) << largest << width << height
        << quint32(0) << quint32(0) << quint32(0) << quint32(0);
    tag("LIST"); out << quint32(116); tag("strl");
    tag("strh"); out << quint32(56);
    tag("vids"); tag("MJPG");
    out << quint32(0) << quint32(0) << quint32(0) // flags, prioridade/idioma, quadros iniciais
        << quint32(1) << quint32(fps) << quint32(0) << count << largest
        << quint32(0xffffffff) << quint32(0)
        << quint16(0) << quint16(0) << quint16(width) << quint16(height);
    tag("strf"); out << quint32(40)
        << quint32(40) << width << height << quint16(1) << quint16(24);
    tag("MJPG");
    out << quint32(width * height * 3) << quint32(0) << quint32(0) << quint32(0) << quint32(0);

    tag("LIST"); out << quint32(movieSize); tag("movi");
    for (int index : order) {
        const QByteArray &jpeg = m_frames.at(index);
        tag("00dc"); out << quint32(jpeg.size());
        out.writeRawData(jpeg.constData(), jpeg.size());
        if (jpeg.size() & 1)
            out << quint8(0);
    }

    tag("idx1"); out << quint32(16 * count);
    quint32 offset = 4; // relativo ao identificador "movi"
    for (int index : order) {
        const quint32 size = m_frames.at(index).size();
        tag("00dc"); out << quint32(0x10) << offset << size;
        offset += 8 + size + (size & 1);
    }

    if (out.status() != QDataStream::Ok || !file.commit())
        return fail(file.errorString());
    return true;
}

QString ProcessRecorder::ffmpegExecutable()
{
#ifdef Q_OS_WIN
    const QString bundledName = QStringLiteral("ffmpeg.exe");
#else
    const QString bundledName = QStringLiteral("ffmpeg");
#endif
    const QString bundled = QDir(QCoreApplication::applicationDirPath())
        .filePath(bundledName);
    if (QFileInfo::exists(bundled) && QFileInfo(bundled).isExecutable())
        return bundled;

    QString executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
#ifdef Q_OS_WIN
    if (executable.isEmpty())
        executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg.exe"));
#endif
    return executable;
}

bool ProcessRecorder::supportsH264Export()
{
    const QString ffmpeg = ffmpegExecutable();
    if (ffmpeg.isEmpty())
        return false;

    QProcess probe;
    probe.setProgram(ffmpeg);
    probe.setArguments({QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
    probe.setProcessChannelMode(QProcess::SeparateChannels);
    probe.start();
    if (!probe.waitForStarted(3000))
        return false;
    if (!probe.waitForFinished(7000)) {
        probe.kill();
        probe.waitForFinished();
        return false;
    }
    if (probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0)
        return false;

    const QByteArray output = probe.readAllStandardOutput()
        + probe.readAllStandardError();
    return output.contains("libx264");
}

bool ProcessRecorder::saveVideo(const QString &path, int fps, QString *error,
                                int targetDurationSeconds) const
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QStringLiteral("avi"))
        return saveAvi(path, fps, error, 0, targetDurationSeconds);

    if (suffix != QStringLiteral("mp4") && suffix != QStringLiteral("mov"))
        return fail(error, tr("Formato de vídeo não suportado. Use AVI, MP4 ou MOV."));

    if (m_frames.isEmpty())
        return fail(error, tr("Nada foi gravado ainda."));

    const QString ffmpeg = ffmpegExecutable();
    if (ffmpeg.isEmpty())
        return fail(error, tr("Para exportar em MP4 ou MOV, instale o FFmpeg ou coloque ffmpeg ao lado do ArisPaint. A exportação AVI continua disponível sem ele."));
    if (!supportsH264Export())
        return fail(error, tr("O FFmpeg encontrado não oferece o codificador H.264 libx264. Instale uma versão com suporte a libx264 ou exporte em AVI."));

    QTemporaryDir temporaryDirectory;
    if (!temporaryDirectory.isValid())
        return fail(error, tr("Não foi possível criar a pasta temporária para a exportação."));

    const QString inputPath = temporaryDirectory.filePath(QStringLiteral("speedpaint.avi"));
    if (!saveAvi(inputPath, fps, error, 0, targetDurationSeconds))
        return false;

    const QString encodedPath = temporaryDirectory.filePath(
        QStringLiteral("speedpaint.") + suffix);
    QProcess process;
    process.setProgram(ffmpeg);
    process.setArguments({
        QStringLiteral("-hide_banner"),
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-nostdin"), QStringLiteral("-y"),
        QStringLiteral("-i"), inputPath,
        QStringLiteral("-an"),
        QStringLiteral("-c:v"), QStringLiteral("libx264"),
        QStringLiteral("-preset"), QStringLiteral("medium"),
        QStringLiteral("-crf"), QStringLiteral("18"),
        QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
        QStringLiteral("-movflags"), QStringLiteral("+faststart"),
        QStringLiteral("-f"), suffix,
        encodedPath
    });
    process.setProcessChannelMode(QProcess::SeparateChannels);

    QEventLoop eventLoop;
    QObject::connect(&process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     &eventLoop, &QEventLoop::quit);
    QObject::connect(&process, &QProcess::errorOccurred, &eventLoop,
                     [&eventLoop](QProcess::ProcessError) { eventLoop.quit(); });
    process.start();
    if (!process.waitForStarted(5000))
        return fail(error, tr("Não foi possível iniciar o FFmpeg: %1").arg(process.errorString()));

    if (process.state() != QProcess::NotRunning)
        eventLoop.exec();

    const QString diagnostic = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString reason = diagnostic.isEmpty()
            ? process.errorString() : diagnostic;
        return fail(error, tr("O FFmpeg não conseguiu gerar o vídeo: %1").arg(reason));
    }

    QFile encodedFile(encodedPath);
    if (!encodedFile.open(QIODevice::ReadOnly) || encodedFile.size() <= 0)
        return fail(error, tr("O FFmpeg terminou sem produzir um arquivo de vídeo válido."));

    QSaveFile destination(path);
    if (!destination.open(QIODevice::WriteOnly))
        return fail(error, destination.errorString());
    while (!encodedFile.atEnd()) {
        const QByteArray chunk = encodedFile.read(1024 * 1024);
        if (chunk.isEmpty() && encodedFile.error() != QFile::NoError) {
            destination.cancelWriting();
            return fail(error, encodedFile.errorString());
        }
        if (destination.write(chunk) != chunk.size()) {
            destination.cancelWriting();
            return fail(error, destination.errorString());
        }
    }
    if (!destination.commit())
        return fail(error, destination.errorString());
    return true;
}

