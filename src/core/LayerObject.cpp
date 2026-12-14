#include "core/LayerObject.h"

#include "core/Document.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>
#include <QPainter>

#include <cmath>

namespace LayerObject {

namespace {

constexpr quint8 Format = 1;
constexpr quint32 VectorWidthsExtension = 0x56505731; // VPW1
constexpr quint32 VectorShapesExtension = 0x56534831; // VSH1

QRect contentBounds(const QImage &image)
{
    int left = image.width(), top = image.height(), right = -1, bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            left = qMin(left, x);
            right = qMax(right, x);
            top = qMin(top, y);
            bottom = y;
        }
    }
    return right < 0 ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

QByteArray fingerprint(const QImage &image, const QRect &area)
{
    // Ida e volta pelo formato sem premultiplicar: é o que o arquivo PNG guarda.
    const QImage stable = image.copy(area)
                              .convertToFormat(QImage::Format_ARGB32)
                              .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QCryptographicHash hash(QCryptographicHash::Sha1);
    for (int y = 0; y < stable.height(); ++y)
        hash.addData(QByteArrayView(reinterpret_cast<const char *>(stable.constScanLine(y)),
                                    qsizetype(stable.width()) * 4));
    return hash.result();
}

template <typename Write>
QByteArray packWith(Kind kind, const QImage &rendered, Write write)
{
    const QRect bounds = contentBounds(rendered);
    if (bounds.isEmpty() && kind != Kind::Vector)
        return {};
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_4);
    out << Format << quint8(kind) << bounds << fingerprint(rendered, bounds);
    write(out);
    return data;
}

}

QImage renderText(const QSize &page, const Text &t)
{
    QImage image = Document::blankImage(page);
    if (image.isNull() || t.text.isEmpty())
        return image;
    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setFont(t.font);
    p.setPen(t.color);
    const int flags = int(Qt::TextWordWrap) | t.alignment | int(Qt::AlignTop);
    p.drawText(QRect(t.position, QSize(qMax(1, t.boxWidth), qMax(1, page.height() * 2))),
               flags, t.text);
    return image;
}

QByteArray pack(const Text &t, const QImage &rendered)
{
    return packWith(Kind::Text, rendered, [&](QDataStream &out) {
        out << t.text << t.font << t.color << t.position << qint32(t.boxWidth)
            << qint32(t.alignment);
    });
}

QByteArray pack(const Comic::Balloon &b, const QImage &rendered)
{
    return packWith(Kind::Balloon, rendered, [&](QDataStream &out) {
        out << qint32(b.shape) << qint32(b.tail) << b.body << double(b.tailLength)
            << double(b.border) << b.text << b.font << qint32(b.fontSize);
    });
}

QByteArray pack(const QVector<VectorStroke> &strokes, const QImage &rendered)
{
    return packWith(Kind::Vector, rendered, [&](QDataStream &out) {
        out << qint32(strokes.size());
        for (const VectorStroke &s : strokes)
            out << s.points << double(s.width) << s.color;
        // Extensão final opcional: leitores antigos continuam reconhecendo o
        // bloco original; leitores novos também aceitam objetos sem esta extensão.
        out << VectorWidthsExtension << qint32(strokes.size());
        for (const VectorStroke &s : strokes)
            out << s.widths;
        bool hasShapes = false;
        for (const VectorStroke &s : strokes)
            hasShapes |= s.closed || s.filled;
        if (hasShapes) {
            out << VectorShapesExtension << qint32(strokes.size());
            for (const VectorStroke &s : strokes)
                out << quint8(s.closed ? 1 : 0) << quint8(s.filled ? 1 : 0);
        }
    });
}

Object unpack(const QByteArray &data, const QImage &current)
{
    Object object;
    if (data.isEmpty() || current.isNull())
        return object;
    QDataStream in(data);
    in.setVersion(QDataStream::Qt_6_4);
    quint8 format = 0, kind = 0;
    QRect stored;
    QByteArray hash;
    in >> format >> kind >> stored >> hash;
    if (in.status() != QDataStream::Ok || format != Format)
        return object;
    const QRect bounds = contentBounds(current);
    if (bounds.size() != stored.size() || fingerprint(current, bounds) != hash)
        return object;
    const QPoint offset = bounds.topLeft() - stored.topLeft();

    if (kind == quint8(Kind::Text)) {
        Text &t = object.text;
        qint32 boxWidth = 0, alignment = 0;
        in >> t.text >> t.font >> t.color >> t.position >> boxWidth >> alignment;
        t.position += offset;
        t.boxWidth = qBound<qint32>(1, boxWidth, Document::MaxSide);
        t.alignment = alignment;
    } else if (kind == quint8(Kind::Balloon)) {
        Comic::Balloon &b = object.balloon;
        qint32 shape = 0, tail = 0, fontSize = 0;
        double tailLength = 0, border = 0;
        in >> shape >> tail >> b.body >> tailLength >> border >> b.text >> b.font >> fontSize;
        if (shape < 0 || shape > qint32(Comic::Balloon::Shape::Caption) || tail < 0
            || tail > qint32(Comic::Balloon::Tail::UpRight))
            return object;
        b.shape = Comic::Balloon::Shape(shape);
        b.tail = Comic::Balloon::Tail(tail);
        b.body.translate(offset);
        b.tailLength = qBound(0.0, tailLength, 4000.0);
        b.border = qBound(0.0, border, 200.0);
        b.fontSize = qBound<qint32>(0, fontSize, 2000);
    } else if (kind == quint8(Kind::Vector)) {
        qint32 count = 0;
        in >> count;
        if (count < 0 || count > 100000)
            return object;
        for (qint32 i = 0; i < count && in.status() == QDataStream::Ok; ++i) {
            VectorStroke s;
            double width = 0;
            in >> s.points >> width >> s.color;
            s.width = std::isfinite(width) ? qBound(0.5, width, 500.0) : 4.0;
            for (QPointF &point : s.points)
                point += offset;
            object.strokes.append(s);
        }
        if (in.status() != QDataStream::Ok)
            return object;

        // Formato legado: sem extensão, todos os pontos usam a largura nominal.
        if (!in.atEnd()) {
            quint32 marker = 0;
            qint32 extensionCount = 0;
            in >> marker >> extensionCount;
            if (in.status() != QDataStream::Ok || marker != VectorWidthsExtension
                || extensionCount != object.strokes.size())
                return object;
            for (VectorStroke &s : object.strokes) {
                in >> s.widths;
                if (in.status() != QDataStream::Ok
                    || (!s.widths.isEmpty() && s.widths.size() != s.points.size()))
                    return Object();
                for (qreal &value : s.widths)
                    value = std::isfinite(value)
                        ? qBound(qreal(0.5), value, qreal(500.0)) : s.width;
            }
        }
        // Metadados opcionais para geometrias fechadas e formas preenchidas.
        if (!in.atEnd()) {
            quint32 marker = 0;
            qint32 extensionCount = 0;
            in >> marker >> extensionCount;
            if (in.status() != QDataStream::Ok || marker != VectorShapesExtension
                || extensionCount != object.strokes.size())
                return Object();
            for (VectorStroke &s : object.strokes) {
                quint8 closed = 0, filled = 0;
                in >> closed >> filled;
                if (in.status() != QDataStream::Ok || closed > 1 || filled > 1)
                    return Object();
                s.closed = closed != 0;
                s.filled = s.closed && filled != 0;
            }
        }
        if (!in.atEnd())
            return Object();
    } else {
        return object;
    }
    if (in.status() == QDataStream::Ok)
        object.kind = Kind(kind);
    return object;
}

int layerAt(const Document &doc, const QPoint &point, Kind kind)
{
    for (int i = doc.layerCount() - 1; i >= 0; --i) {
        const Layer &layer = doc.layer(i);
        if (layer.object.isEmpty() || !doc.isLayerShown(i))
            continue;
        if (unpack(layer.object, layer.image).kind == kind
            && contentBounds(layer.image).contains(point))
            return i;
    }
    return -1;
}

}
