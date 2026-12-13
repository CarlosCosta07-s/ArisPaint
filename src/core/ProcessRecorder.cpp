#include "core/ProcessRecorder.h"

#include <QBuffer>
#include <QDataStream>
#include <QPainter>
#include <QSaveFile>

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

bool ProcessRecorder::saveAvi(const QString &path, int fps, QString *error, int holdSeconds) const
{
    auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return false;
    };
    if (m_frames.isEmpty())
        return fail(tr("Nada foi gravado ainda."));
    fps = qBound(1, fps, 60);

    // Sequência exibida: os quadros gravados e o último repetido no final.
    QVector<int> order;
    for (int i = 0; i < m_frames.size(); ++i)
        order.append(i);
    for (int i = 0; i < fps * qBound(0, holdSeconds, 10); ++i)
        order.append(m_frames.size() - 1);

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
