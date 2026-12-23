#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <QtGlobal>
#include <QVector>

#include <functional>

class Document;

// Ações automáticas: passos gravados uma vez e repetidos com um clique.
namespace AutoAction {

enum class Op { NewLayer, DuplicateLayer, RemoveLayer, MergeDown, Blend, Opacity, Clipping,
                AlphaLock, Filter, ClippingBase };

struct Step {
    Op op = Op::NewLayer;
    int value = 0;    // modo, opacidade (%), ligado/desligado ou Filters::Type
    int a = 0;        // parâmetros do filtro
    int b = 0;
    double c = 1.0;
    QColor from = Qt::black;
    QColor to = Qt::white;
    quint64 clippingBaseId = 0;
};

struct Action {
    QString name;
    QVector<Step> steps;
};

// Acrescenta um passo, juntando ajustes seguidos (ex.: arrastar a opacidade).
void append(QVector<Step> &steps, const Step &step);
// Executa tudo na camada ativa como uma única etapa de desfazer. "filter" aplica
// um filtro respeitando a seleção; sem ela, vale a camada inteira.
void play(Document &doc, const QVector<Step> &steps,
          const std::function<void(const Step &)> &filter = {});
QString describe(const Step &step);

QByteArray toJson(const QVector<Action> &actions);
QVector<Action> fromJson(const QByteArray &json);

}
