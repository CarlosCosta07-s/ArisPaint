#include "core/SvgExport.h"

#include "core/Document.h"
#include "core/LayerObject.h"
#include "core/VectorLayer.h"

#include <QCoreApplication>
#include <QPainterPath>
#include <QSaveFile>

#include <cmath>

namespace SvgExport {

namespace {

QString tr(const char *text) { return QCoreApplication::translate("SvgExport", text); }

QString number(qreal value)
{
    if (!std::isfinite(value))
        return QStringLiteral("0");
    QString text = QString::number(value, 'f', 3);
    if (text.contains(QLatin1Char('.'))) {
        while (text.endsWith(QLatin1Char('0')))
            text.chop(1);
        if (text.endsWith(QLatin1Char('.')))
            text.chop(1);
    }
    return text == QLatin1String("-0") ? QStringLiteral("0") : text;
}

QString escape(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != 0x09 && u != 0x0A && u != 0x0D)
            continue; // caracteres de controle não existem em XML 1.0
        if (u == 0xFFFE || u == 0xFFFF)
            continue;
        if (c == QLatin1Char('&')) out += QLatin1String("&amp;");
        else if (c == QLatin1Char('<')) out += QLatin1String("&lt;");
        else if (c == QLatin1Char('>')) out += QLatin1String("&gt;");
        else if (c == QLatin1Char('"')) out += QLatin1String("&quot;");
        else out += c;
    }
    return out;
}

QString pathData(const QPainterPath &path, bool close)
{
    QString d;
    const int count = path.elementCount();
    for (int i = 0; i < count; ++i) {
        const QPainterPath::Element e = path.elementAt(i);
        if (!d.isEmpty())
            d += QLatin1Char(' ');
        switch (e.type) {
        case QPainterPath::MoveToElement:
            d += QStringLiteral("M%1 %2").arg(number(e.x), number(e.y));
            break;
        case QPainterPath::LineToElement:
            d += QStringLiteral("L%1 %2").arg(number(e.x), number(e.y));
            break;
        case QPainterPath::CurveToElement:
            if (i + 2 < count) {
                const QPainterPath::Element c2 = path.elementAt(i + 1);
                const QPainterPath::Element end = path.elementAt(i + 2);
                d += QStringLiteral("C%1 %2 %3 %4 %5 %6")
                         .arg(number(e.x), number(e.y), number(c2.x), number(c2.y),
                              number(end.x), number(end.y));
                i += 2;
            }
            break;
        case QPainterPath::CurveToDataElement:
            break; // consumido junto com o CurveToElement
        }
    }
    if (close && !d.isEmpty())
        d += QStringLiteral(" Z");
    return d;
}

QString colorAttributes(const QString &prefix, const QColor &color)
{
    QString text = QStringLiteral(" %1=\"%2\"").arg(prefix, color.name(QColor::HexRgb));
    if (color.alpha() < 255)
        text += QStringLiteral(" %1-opacity=\"%2\"").arg(prefix, number(color.alphaF()));
    return text;
}

bool finite(const VectorStroke &stroke)
{
    for (const QPointF &p : stroke.points)
        if (!std::isfinite(p.x()) || !std::isfinite(p.y()))
            return false;
    return std::isfinite(stroke.width);
}

QString strokeElement(const VectorStroke &stroke)
{
    const VectorLayer::Outline shape = VectorLayer::outline(stroke);
    const QString d = pathData(shape.path, shape.closed);
    if (d.isEmpty())
        return {};
    QString out = QStringLiteral("<path d=\"%1\"").arg(d);
    out += shape.fill ? colorAttributes(QStringLiteral("fill"), stroke.color)
                      : QStringLiteral(" fill=\"none\"");
    if (shape.strokeWidth > 0) {
        out += colorAttributes(QStringLiteral("stroke"), stroke.color);
        out += QStringLiteral(" stroke-width=\"%1\" stroke-linecap=\"round\""
                              " stroke-linejoin=\"round\"").arg(number(shape.strokeWidth));
    }
    out += QStringLiteral("/>");
    return out;
}

// Modos de mesclagem do CSS equivalentes aos do documento; vazio se não há equivalente.
QString blendName(QPainter::CompositionMode mode)
{
    switch (mode) {
    case QPainter::CompositionMode_Multiply: return QStringLiteral("multiply");
    case QPainter::CompositionMode_Screen: return QStringLiteral("screen");
    case QPainter::CompositionMode_Overlay: return QStringLiteral("overlay");
    case QPainter::CompositionMode_Darken: return QStringLiteral("darken");
    case QPainter::CompositionMode_Lighten: return QStringLiteral("lighten");
    case QPainter::CompositionMode_ColorDodge: return QStringLiteral("color-dodge");
    case QPainter::CompositionMode_ColorBurn: return QStringLiteral("color-burn");
    case QPainter::CompositionMode_HardLight: return QStringLiteral("hard-light");
    case QPainter::CompositionMode_SoftLight: return QStringLiteral("soft-light");
    case QPainter::CompositionMode_Difference: return QStringLiteral("difference");
    case QPainter::CompositionMode_Exclusion: return QStringLiteral("exclusion");
    case QPainter::CompositionMode_Plus: return QStringLiteral("plus-lighter");
    default: return {};
    }
}

} // namespace

bool build(const Document &doc, Result *result, QString *error)
{
    Result out;
    const QVector<Layer> &layers = doc.layers();
    const QVector<LayerGroup> &groups = doc.groups();
    auto findGroup = [&groups](quint32 id) -> const LayerGroup * {
        for (const LayerGroup &group : groups)
            if (group.id == id)
                return &group;
        return nullptr;
    };

    QString body;
    int rasterLayers = 0;
    quint32 openGroup = 0;
    auto closeGroup = [&] {
        if (openGroup != 0)
            body += QStringLiteral("</g>\n");
        openGroup = 0;
    };

    for (int i = 0; i < layers.size(); ++i) {
        const Layer &layer = layers.at(i);
        const LayerGroup *group = findGroup(layer.groupId);
        if (!layer.visible || (group && !group->visible))
            continue;
        if (layer.adjustmentLayer) {
            if (layer.adjustments.enabled)
                out.notes << tr("O ajuste da camada “%1” não é aplicado no SVG.").arg(layer.name);
            continue;
        }

        const LayerObject::Object object = LayerObject::unpack(layer.object, layer.image);
        if (object.kind != LayerObject::Kind::Vector) {
            ++rasterLayers;
            continue;
        }

        QString strokes;
        int strokeCount = 0;
        for (const VectorStroke &stroke : object.strokes) {
            if (!finite(stroke))
                continue;
            const QString element = strokeElement(stroke);
            if (element.isEmpty())
                continue;
            strokes += QStringLiteral("    ") + element + QLatin1Char('\n');
            ++strokeCount;
        }
        if (strokeCount == 0)
            continue;

        if (group && openGroup != group->id) {
            closeGroup();
            body += QStringLiteral("  <g id=\"grupo-%1\"").arg(group->id);
            if (group->opacity < 1.0)
                body += QStringLiteral(" opacity=\"%1\"").arg(number(group->opacity));
            // O grupo é composto à parte, como na composição do documento.
            body += QStringLiteral(" style=\"isolation:isolate\"><title>%1</title>\n")
                        .arg(escape(group->name));
            openGroup = group->id;
        } else if (!group) {
            closeGroup();
        }

        QString attributes = QStringLiteral(" id=\"camada-%1\"").arg(i + 1);
        if (layer.opacity < 1.0)
            attributes += QStringLiteral(" opacity=\"%1\"")
                              .arg(number(qBound(qreal(0), layer.opacity, qreal(1))));
        const QString blend = blendName(layer.blend);
        if (!blend.isEmpty())
            attributes += QStringLiteral(" style=\"mix-blend-mode:%1\"").arg(blend);
        else if (layer.blend != QPainter::CompositionMode_SourceOver)
            out.notes << tr("O modo de mesclagem da camada “%1” não tem equivalente no SVG.")
                             .arg(layer.name);
        if (clippingBase(layers, i) >= 0)
            out.notes << tr("O recorte da camada “%1” não é aplicado no SVG.").arg(layer.name);
        if (!layer.mask.isNull() && layer.maskEnabled)
            out.notes << tr("A máscara da camada “%1” não é aplicada no SVG.").arg(layer.name);
        if (layer.effects.hasEffects())
            out.notes << tr("Os efeitos da camada “%1” não são aplicados no SVG.").arg(layer.name);

        body += QStringLiteral("  <g%1><title>%2</title>\n%3  </g>\n")
                    .arg(attributes, escape(layer.name), strokes);
        ++out.layers;
        out.strokes += strokeCount;
    }
    closeGroup();

    if (out.layers == 0) {
        if (error)
            *error = tr("O documento não tem camadas vetoriais visíveis com traços para exportar.");
        return false;
    }
    if (rasterLayers > 0)
        out.notes << tr("%1 camada(s) de pixels visível(is) não entram no SVG.").arg(rasterLayers);

    const QSize size = doc.size();
    QString svg = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\""
        " viewBox=\"0 0 %1 %2\">\n").arg(size.width()).arg(size.height());
    svg += body;
    svg += QStringLiteral("</svg>\n");
    out.svg = svg.toUtf8();
    if (result)
        *result = out;
    return true;
}

bool save(const Document &doc, const QString &path, QString *error, QStringList *notes)
{
    Result result;
    if (!build(doc, &result, error))
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    if (file.write(result.svg) != result.svg.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (notes)
        *notes = result.notes;
    return true;
}

}
