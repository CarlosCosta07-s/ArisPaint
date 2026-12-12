#include "core/FileIO.h"

#include "core/Document.h"

#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>

namespace {

constexpr quint32 Magic = 0x41524953; // "ARIS"
constexpr quint32 Version = 2; // 2: recorte e bloqueio de transparência

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

bool validSize(const QSize &s)
{
    if (s.width() <= 0 || s.height() <= 0
        || s.width() > Document::MaxSide || s.height() > Document::MaxSide) {
        return false;
    }

    const quint64 pixels = static_cast<quint64>(s.width())
        * static_cast<quint64>(s.height());
    return pixels <= Document::MaxPixels;
}

}

namespace FileIO {

bool saveProject(const Document &doc, const QString &path, QString *error)
{
    // QSaveFile só substitui o arquivo antigo se a gravação inteira der certo.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, file.errorString());

    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_4);
    out << Magic << Version << doc.size() << qint32(doc.layerCount());
    for (const Layer &l : doc.layers()) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if (!l.image.save(&buffer, "PNG"))
            return fail(error, Document::tr("Não foi possível codificar uma camada."));
        out << l.name << l.visible << double(l.opacity) << qint32(l.blend) << png << l.clipping << l.alphaLock;
    }
    if (out.status() != QDataStream::Ok || !file.commit())
        return fail(error, file.errorString());
    return true;
}

bool loadProject(Document &doc, const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());
    if (file.size() < 0
        || static_cast<quint64>(file.size()) > Document::MaxDocumentBytes) {
        return fail(error, Document::tr("Arquivo de projeto excede o limite de 512 MiB."));
    }

    const QString invalid = Document::tr("O arquivo não é um projeto ArisPaint válido.");
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_4);

    quint32 magic = 0, version = 0;
    in >> magic >> version;
    if (magic != Magic)
        return fail(error, invalid);
    if (version < 1 || version > Version)
        return fail(error, Document::tr("Projeto criado por outra versão do ArisPaint."));

    QSize size;
    qint32 count = 0;
    in >> size >> count;
    if (!validSize(size) || count < 1 || count > Document::MaxLayers)
        return fail(error, invalid);

    const quint64 pixels = static_cast<quint64>(size.width())
        * static_cast<quint64>(size.height());
    const quint64 bytesPerLayer = pixels * 4ULL;
    if (bytesPerLayer > Document::MaxDocumentBytes / static_cast<quint64>(count)) {
        return fail(error, Document::tr("As camadas do projeto excedem o limite de memória de 512 MiB."));
    }

    QVector<Layer> layers;
    for (int i = 0; i < count; ++i) {
        Layer l;
        double opacity = 1;
        qint32 blend = 0;
        QByteArray png;
        in >> l.name >> l.visible >> opacity >> blend >> png;
        if (version >= 2)
            in >> l.clipping >> l.alphaLock;
        if (in.status() != QDataStream::Ok || blend < 0 || blend > QPainter::CompositionMode_Exclusion)
            return fail(error, invalid);

        QBuffer buffer(&png);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "PNG");
        if (reader.size() != size) // confere antes de decodificar
            return fail(error, invalid);
        l.image = reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (l.image.isNull())
            return fail(error, invalid);
        l.opacity = qBound(0.0, opacity, 1.0);
        l.blend = static_cast<QPainter::CompositionMode>(blend);
        layers.append(l);
    }
    doc.load(size, layers);
    return true;
}

bool importImage(Document &doc, const QString &path, QString *error)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (reader.size().isValid() && !validSize(reader.size()))
        return fail(error, Document::tr("Imagem grande demais (máximo de %1 px por lado).").arg(Document::MaxSide));
    const QImage image = reader.read();
    if (image.isNull())
        return fail(error, reader.errorString());
    if (!validSize(image.size()))
        return fail(error, Document::tr("Imagem grande demais (máximo de %1 px por lado).").arg(Document::MaxSide));
    doc.load(image.size(), {Layer{QFileInfo(path).completeBaseName(),
                                  image.convertToFormat(QImage::Format_ARGB32_Premultiplied)}});
    return true;
}

bool exportImage(const Document &doc, const QString &path, QString *error)
{
    QImage image = doc.composite();
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != "png") { // sem transparência: usa fundo branco
        QImage flat(image.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter(&flat).drawImage(0, 0, image);
        image = flat;
    }
    QImageWriter writer(path);
    writer.setQuality(95);
    if (!writer.write(image))
        return fail(error, writer.errorString());
    return true;
}

}
