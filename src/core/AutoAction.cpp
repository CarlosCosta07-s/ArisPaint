#include "core/AutoAction.h"

#include "core/Document.h"
#include "core/Filters.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace AutoAction {

void append(QVector<Step> &steps, const Step &step)
{
    if (step.op == Op::Opacity && !steps.isEmpty() && steps.constLast().op == Op::Opacity)
        steps.last() = step;
    else
        steps.append(step);
}

void play(Document &doc, const QVector<Step> &steps, const std::function<void(const Step &)> &filter)
{
    if (steps.isEmpty())
        return;
    doc.beginUndoMacro(QCoreApplication::translate("AutoAction", "Ação automática"));
    for (const Step &step : steps) {
        const int layer = doc.activeIndex();
        switch (step.op) {
        case Op::NewLayer: doc.addLayer(); break;
        case Op::DuplicateLayer: doc.duplicateLayer(); break;
        case Op::RemoveLayer: doc.removeLayer(); break;
        case Op::MergeDown: doc.mergeDown(); break;
        case Op::Blend:
            doc.setLayerBlend(layer, QPainter::CompositionMode(step.value));
            break;
        case Op::Opacity: doc.setLayerOpacity(layer, step.value / 100.0); break;
        case Op::Clipping: doc.setLayerClipping(layer, step.value != 0); break;
        case Op::ClippingBase:
            if (step.clippingBaseId != 0)
                doc.setLayerClippingBase(layer, step.clippingBaseId);
            break;
        case Op::AlphaLock: doc.setLayerAlphaLock(layer, step.value != 0); break;
        case Op::Filter:
            if (doc.activeLayer().adjustmentLayer || doc.activeLayer().locked
                || !doc.isLayerShown(layer))
                break;
            if (filter) {
                filter(step);
            } else {
                doc.replacePixels(layer, doc.rect(),
                                  Filters::apply(doc.activeLayer().image,
                                                 Filters::Type(step.value), step.a, step.b,
                                                 step.c, step.from, step.to),
                                  QStringLiteral("Filtro"));
            }
            break;
        }
    }
    doc.endUndoMacro();
}

QString describe(const Step &step)
{
    auto tr = [](const char *text) { return QCoreApplication::translate("AutoAction", text); };
    switch (step.op) {
    case Op::NewLayer: return tr("Nova camada");
    case Op::DuplicateLayer: return tr("Duplicar camada");
    case Op::RemoveLayer: return tr("Excluir camada");
    case Op::MergeDown: return tr("Mesclar para baixo");
    case Op::Blend: return tr("Modo de mesclagem");
    case Op::Opacity: return tr("Opacidade %1%").arg(step.value);
    case Op::Clipping: return step.value ? tr("Ligar recorte") : tr("Desligar recorte");
    case Op::ClippingBase: return tr("Definir base da máscara de recorte");
    case Op::AlphaLock:
        return step.value ? tr("Bloquear transparência") : tr("Liberar transparência");
    case Op::Filter: return tr("Filtro");
    }
    return QString();
}

QByteArray toJson(const QVector<Action> &actions)
{
    QJsonArray list;
    for (const Action &action : actions) {
        QJsonArray steps;
        for (const Step &s : action.steps)
            steps.append(QJsonObject{{"op", int(s.op)}, {"value", s.value}, {"a", s.a},
                                     {"b", s.b}, {"c", s.c},
                                     {"from", s.from.name(QColor::HexArgb)},
                                     {"to", s.to.name(QColor::HexArgb)},
                                     {"clippingBaseId", QString::number(s.clippingBaseId)}});
        list.append(QJsonObject{{"name", action.name}, {"steps", steps}});
    }
    return QJsonDocument(list).toJson(QJsonDocument::Compact);
}

QVector<Action> fromJson(const QByteArray &json)
{
    QVector<Action> result;
    const QJsonArray list = QJsonDocument::fromJson(json).array();
    for (const QJsonValue &item : list) {
        Action action;
        action.name = item[QLatin1String("name")].toString();
        const QJsonArray steps = item[QLatin1String("steps")].toArray();
        for (const QJsonValue &v : steps) {
            const int op = v[QLatin1String("op")].toInt(-1);
            if (op < 0 || op > int(Op::ClippingBase))
                continue;
            Step s;
            s.op = Op(op);
            s.value = v[QLatin1String("value")].toInt();
            s.a = v[QLatin1String("a")].toInt();
            s.b = v[QLatin1String("b")].toInt();
            s.c = v[QLatin1String("c")].toDouble(1.0);
            s.from = QColor(v[QLatin1String("from")].toString());
            s.to = QColor(v[QLatin1String("to")].toString());
            s.clippingBaseId = v[QLatin1String("clippingBaseId")].toString()
                .toULongLong();
            action.steps.append(s);
        }
        if (!action.name.isEmpty() && !action.steps.isEmpty())
            result.append(action);
    }
    return result;
}

}
