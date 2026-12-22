#include "core/Animation.h"

#include "core/Document.h"

#include <QPainter>

namespace Animation {

QVector<Unit> units(const QVector<Layer> &layers)
{
    QVector<Unit> result;
    for (int i = 0; i < layers.size(); ++i) {
        // Uma camada de ajuste altera a renderização, mas não é um quadro.
        if (layers.at(i).adjustmentLayer)
            continue;
        const quint32 group = layers.at(i).groupId;
        if (group != 0 && !result.isEmpty() && result.constLast().groupId == group)
            result.last().last = i;
        else
            result.append({i, i, group});
    }
    return result;
}

int firstFrame(const Document &doc)
{
    return doc.animation().background && units(doc.layers()).size() > 1 ? 1 : 0;
}

int unitOf(const QVector<Unit> &list, int layer)
{
    for (int i = 0; i < list.size(); ++i)
        if (layer >= list.at(i).first && layer <= list.at(i).last)
            return i;
    return -1;
}

QVector<bool> shownLayers(const Document &doc, int unit, bool background)
{
    const QVector<Layer> &layers = doc.layers();
    const QVector<Unit> list = units(layers);
    QVector<bool> shown(doc.layerCount(), false);
    auto show = [&](int u) {
        if (u < 0 || u >= list.size())
            return;
        for (int i = list.at(u).first; i <= list.at(u).last; ++i)
            shown[i] = true;
    };
    show(unit);
    if (background && firstFrame(doc) == 1)
        show(0);
    // Ajustes sem pasta atuam sobre toda a composição abaixo deles.
    // Ajustes dentro de uma pasta só pertencem ao quadro dessa mesma pasta.
    for (int i = 0; i < layers.size(); ++i) {
        if (!layers.at(i).adjustmentLayer)
            continue;
        const quint32 adjustmentGroup = layers.at(i).groupId;
        for (int below = 0; below < i; ++below) {
            if (shown.at(below)
                && (adjustmentGroup == 0 || layers.at(below).groupId == adjustmentGroup)) {
                shown[i] = true;
                break;
            }
        }
    }
    return shown;
}

QImage render(const Document &doc, const QVector<bool> &shown)
{
    QVector<Layer> layers = doc.layers();
    for (int i = 0; i < layers.size(); ++i)
        layers[i].visible = layers.at(i).visible && shown.value(i);
    QImage image = Document::blankImage(doc.size());
    if (image.isNull())
        return image;
    QPainter p(&image);
    composeLayers(p, layers, doc.groups(), doc.rect());
    return image;
}

QVector<QImage> frames(const Document &doc)
{
    QVector<QImage> result;
    const int count = units(doc.layers()).size();
    for (int unit = firstFrame(doc); unit < count; ++unit)
        result.append(render(doc, shownLayers(doc, unit, true)));
    return result;
}


QVector<int> holds(const Document &doc)
{
    QVector<int> result;
    const QVector<Unit> list = units(doc.layers());
    for (int unit = firstFrame(doc); unit < list.size(); ++unit)
        result.append(qBound(1, doc.layer(list.at(unit).last).frameHold, AnimationSettings::MaxHold));
    return result;
}

QVector<int> tickMap(const QVector<int> &holds)
{
    QVector<int> map;
    for (int i = 0; i < holds.size(); ++i)
        for (int n = 0; n < qMax(1, holds.at(i)); ++n)
            map.append(i);
    return map;
}

QVector<int> playbackMap(const QVector<int> &holds, bool pingPong)
{
    QVector<int> result = tickMap(holds);
    if (!pingPong || holds.size() < 3)
        return result;

    // Volta somente pelos quadros intermediários. As pontas não são
    // duplicadas quando a reprodução reinicia o ciclo.
    for (int frame = holds.size() - 2; frame >= 1; --frame) {
        for (int n = 0; n < qMax(1, holds.at(frame)); ++n)
            result.append(frame);
    }
    return result;
}

QVector<QImage> expand(const QVector<QImage> &frames, const QVector<int> &holds)
{
    QVector<QImage> result;
    for (int i = 0; i < frames.size(); ++i)
        for (int n = 0; n < qMax(1, holds.value(i, 1)); ++n)
            result.append(frames.at(i));
    return result;
}

int durationMs(const QVector<int> &holds, int fps)
{
    int ticks = 0;
    for (int h : holds)
        ticks += qMax(1, h);
    return int(qint64(ticks) * 1000 / qMax(1, fps));
}

}
